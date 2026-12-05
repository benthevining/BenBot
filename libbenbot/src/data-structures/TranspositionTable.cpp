/*
 * ======================================================================================
 *
 * ░▒▓███████▓▒░░▒▓████████▓▒░▒▓███████▓▒░       ░▒▓███████▓▒░ ░▒▓██████▓▒░▒▓████████▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓███████▓▒░░▒▓██████▓▒░ ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓███████▓▒░░▒▓████████▓▒░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░ ░▒▓██████▓▒░  ░▒▓█▓▒░
 *
 * ======================================================================================
 */

// the transposition table is a bucket-style hash map
// each "cluster" is an array of entries; the root table is an array of clusters
// a coarse lookup using the Zobrist key gets you to the right cluster,
// then the lowest 16 bits of the Zobrist key are used to identify entries within a cluster
// each entry is packed into a 64-bit integer & stored in an atomic, so that entries can't be torn when several
// threads read & write the table at once. Relaxed loads & stores of these are plain moves on x86-64 & arm64.
// The slots are atomic integers rather than atomic Entry structs, because gcc unpacks every field of an atomic
// struct as soon as it's loaded, which made find() take ~5x as many instructions per slot on x86 (#767)

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint> // IWYU pragma: keep
#include <functional>
#include <iterator>
#include <libbenbot/data-structures/TranspositionTable.hpp>
#include <libbenbot/eval/Score.hpp>
#include <libbenbot/search/Bounds.hpp>
#include <libbenbot/search/Constants.hpp>
#include <libchess/game/Position.hpp>
#include <libutil/Math.hpp>
#include <libutil/Memory.hpp>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <ranges>
#include <span>
#include <utility>

namespace ben_bot {

using std::size_t;

// entries store the searched depth in 8 bits. The deepest node that the search stores is a child
// of the root in the deepest iteration
static_assert(TranspositionTable::MAX_SEARCHED_DEPTH <= std::numeric_limits<std::uint8_t>::max());
static_assert(search::MAX_DEPTH - 1uz <= TranspositionTable::MAX_SEARCHED_DEPTH);

inline constexpr auto GENERATION_DELTA = 8uz;
inline constexpr auto GENERATION_CYCLE = 255uz + GENERATION_DELTA;

struct TranspositionTable::Entry final {
    std::uint16_t key { UINT16_C(0) }; // the lowest 16 bits of the position's Zobrist key

    Move move;

    eval::Value eval { 0 };

    // the searched depth. Every node that's stored was searched with a depth of at least 1, so
    // empty slots are marked with a depth of 0
    std::uint8_t depth { UINT8_C(0) };

    // the generation is in the highest 5 bits (it steps by GENERATION_DELTA), & the eval type
    // is in the lowest 2
    std::uint8_t genBound { UINT8_C(0) };

    [[nodiscard]] auto occupied() const noexcept -> bool
    {
        return std::cmp_greater(depth, 0);
    }

    [[nodiscard]] auto searched_depth() const noexcept -> size_t
    {
        assert(occupied());

        return depth;
    }

    [[nodiscard]] auto eval_type() const noexcept -> EvalType
    {
        return static_cast<EvalType>(genBound & EVAL_TYPE_MASK);
    }

    [[nodiscard]] auto relative_age(const std::uint8_t gen) const noexcept -> std::uint8_t
    {
        const auto entryGen = genBound & GENERATION_MASK;

        return (GENERATION_CYCLE + gen - entryGen) & GENERATION_MASK;
    }

    [[nodiscard]] auto read() const noexcept -> TTData
    {
        std::optional<Move> bestMove;

        if (not move.is_null())
            bestMove.emplace(move);

        return {
            .searchedDepth = searched_depth(),
            .eval          = eval,
            .evalType      = eval_type(),
            .bestMove      = bestMove
        };
    }

    // these read a field straight out of a packed entry, so that a slot can be skipped
    // without unpacking all of it
    [[nodiscard]] static auto packed_key(const std::uint64_t bits) noexcept -> std::uint16_t
    {
        return static_cast<std::uint16_t>(bits >> KEY_OFFSET);
    }

    [[nodiscard]] static auto packed_occupied(const std::uint64_t bits) noexcept -> bool
    {
        return static_cast<std::uint8_t>(bits >> DEPTH_OFFSET) != UINT8_C(0);
    }

    [[nodiscard]] auto pack() const noexcept -> std::uint64_t
    {
        return (std::uint64_t { key } << KEY_OFFSET)
             | (std::uint64_t { std::bit_cast<std::uint16_t>(move) } << MOVE_OFFSET)
             | (std::uint64_t { std::bit_cast<std::uint16_t>(eval) } << EVAL_OFFSET)
             | (std::uint64_t { depth } << DEPTH_OFFSET)
             | (std::uint64_t { genBound } << GEN_BOUND_OFFSET);
    }

    [[nodiscard]] static auto unpack(const std::uint64_t bits) noexcept -> Entry
    {
        return {
            .key      = packed_key(bits),
            .move     = std::bit_cast<Move>(static_cast<std::uint16_t>(bits >> MOVE_OFFSET)),
            .eval     = std::bit_cast<eval::Value>(static_cast<std::uint16_t>(bits >> EVAL_OFFSET)),
            .depth    = static_cast<std::uint8_t>(bits >> DEPTH_OFFSET),
            .genBound = static_cast<std::uint8_t>(bits >> GEN_BOUND_OFFSET)
        };
    }

    void save(
        const std::uint16_t keyToUse,
        const TTData&       data,
        const std::uint8_t  gen) noexcept
    {
        // a fail-low has no best move. If this entry is already for the same position, keep
        // the best move it has, since that's still our best guess for move ordering
        if (data.bestMove.has_value() or keyToUse != key)
            move = data.bestMove.value_or(Move { });

        // a depth of 0 would mark the slot as empty, & a deeper search would wrap around in
        // the 8 bits we store it in
        assert(data.searchedDepth > 0uz);
        assert(data.searchedDepth <= MAX_SEARCHED_DEPTH);

        key      = keyToUse;
        depth    = static_cast<std::uint_least8_t>(data.searchedDepth);
        genBound = static_cast<std::uint8_t>(gen | std::to_underlying(data.evalType));
        eval     = static_cast<std::int16_t>(data.eval);
    }

private:
    static constexpr auto GENERATION_MASK = 248uz; // highest 5 bits
    static constexpr auto EVAL_TYPE_MASK  = 3uz;   // lowest 2 bits

    // where each field goes in a packed entry
    static constexpr auto KEY_OFFSET       = 0uz;
    static constexpr auto MOVE_OFFSET      = 16uz;
    static constexpr auto EVAL_OFFSET      = 32uz;
    static constexpr auto DEPTH_OFFSET     = 48uz;
    static constexpr auto GEN_BOUND_OFFSET = 56uz;
};

static_assert(GENERATION_DELTA > TranspositionTable::MAX_EVAL_TYPE,
    "The generation & eval type must fit in the same byte without overlapping");

// this isn't util::memory::CacheLineSize, because that's 128 bytes on Apple silicon & 64 on x86. The
// number of entries per cluster changes which entries get replaced, so the search (& bench) would
// be different on different platforms
inline constexpr auto ClusterSize = 64uz;

struct alignas(ClusterSize) TranspositionTable::Cluster final {
    // 8 would fit, but that changes which entries get replaced (& didn't test well in #767), so this
    // keeps the 6 that fit before entries were packed into 8 bytes & the rest of the cluster is padding
    static constexpr auto NumRecords = 6uz;

    // value-initialized, so every slot starts empty
    std::array<Slot, NumRecords> records { };
};

TranspositionTable::TranspositionTable(TranspositionTable&& other) noexcept
    : table { std::exchange(other.table, nullptr) }
    , clusterCount { std::exchange(other.clusterCount, 0uz) }
    , generation { std::exchange(other.generation, 0) }
{
    // NB. need to do these asserts within class scope so Cluster is available

    static_assert(
        std::has_single_bit(sizeof(Cluster)),
        "TranspositionTable::Cluster size should be a power of 2!");

    static_assert(
        sizeof(Cluster) == ClusterSize,
        "TranspositionTable::Cluster should be exactly ClusterSize bytes!");

    static_assert(
        Slot::is_always_lock_free,
        "TranspositionTable slots should be lock-free!");
}

auto TranspositionTable::operator=(TranspositionTable&& other) noexcept -> TranspositionTable&
{
    deallocate();

    table        = std::exchange(other.table, nullptr);
    clusterCount = std::exchange(other.clusterCount, 0uz);
    generation   = std::exchange(other.generation, 0);

    return *this;
}

// this function serves to add a bounds check and avoid warnings about raw pointer arithmetic
auto TranspositionTable::index_table(const size_t clusterIdx) const noexcept -> Cluster&
{
    assert(clusterIdx < clusterCount);

    return *std::next(
        table,
        static_cast<std::ptrdiff_t>(clusterIdx));
}

void TranspositionTable::resize(const size_t sizeMB)
{
    const auto newClusterCount = (sizeMB * 1024uz * 1024uz) / sizeof(Cluster);

    if (clusterCount == newClusterCount)
        return;

    deallocate();

    clusterCount = newClusterCount;

    table = static_cast<Cluster*>(
        util::memory::page_aligned_alloc(
            clusterCount * sizeof(Cluster)));

    if (table == nullptr) {
        clusterCount = 0uz;
        throw std::bad_alloc { };
    }

    std::uninitialized_default_construct_n(table, clusterCount);
}

void TranspositionTable::clear()
{
    for (auto i = 0uz; i < clusterCount; ++i)
        for (auto& slot : index_table(i).records)
            slot.store(Entry { }.pack(), std::memory_order::relaxed);
}

void TranspositionTable::deallocate()
{
    std::destroy_n(table, clusterCount);

    util::memory::page_aligned_free(table);

    table        = nullptr;
    clusterCount = 0uz;
}

auto TranspositionTable::hashfull() const -> size_t
{
    const auto indices = std::views::iota(
        0uz,
        std::min(1000uz, clusterCount));

    const auto count = std::transform_reduce(
        indices.begin(), indices.end(),
        0uz,
        std::plus<void> { },
        [this](const size_t idx) {
            return static_cast<size_t>(std::ranges::count_if(
                index_table(idx).records,
                [gen = generation](const Slot& slot) {
                    const auto entry = Entry::unpack(slot.load(std::memory_order::relaxed));

                    return entry.occupied()
                       and entry.relative_age(gen) == 0uz;
                }));
        });

    return count / Cluster::NumRecords;
}

void TranspositionTable::new_search() noexcept
{
    generation += GENERATION_DELTA;
}

auto TranspositionTable::find_cluster(const Position::Hash key) const noexcept -> std::span<Slot>
{
    return index_table(
        util::math::mul_hi64(key, clusterCount))
        .records;
}

auto TranspositionTable::find(const Position& pos) const -> std::optional<TTData>
{
    // the lowest 16 bits are the key within the cluster
    const auto key = static_cast<std::uint16_t>(pos.hash);

    for (const auto& slot : find_cluster(pos.hash)) {
        // each slot is only loaded once, since another thread might write to it in between
        if (const auto bits = slot.load(std::memory_order::relaxed);
            Entry::packed_occupied(bits) and Entry::packed_key(bits) == key) {
            return Entry::unpack(bits).read();
        }
    }

    return std::nullopt;
}

auto TranspositionTable::probe_eval(
    const Position& pos, const size_t depth,
    const search::Bounds& bounds, const size_t plyFromRoot) const
    -> std::optional<ProbedEval>
{
    return find(pos)
        .and_then([depth, &bounds, plyFromRoot](const TTData& data) {
            return probe_eval(data, depth, bounds, plyFromRoot);
        });
}

auto TranspositionTable::probe_eval(
    const TTData& data, const size_t depth,
    const search::Bounds& bounds, const size_t plyFromRoot)
    -> std::optional<ProbedEval>
{
    if (data.searchedDepth < depth)
        return std::nullopt;

    const auto eval = eval::Score::from_tt(data.eval, plyFromRoot);

    switch (data.evalType) {
        default: [[fallthrough]];
        case EvalType::Exact:
            return std::make_pair(eval.value, data.evalType);

        case EvalType::Alpha: {
            if (eval < bounds.alpha)
                return std::make_pair(eval.value, data.evalType);

            break;
        }

        case EvalType::Beta: {
            if (eval >= bounds.beta)
                return std::make_pair(eval.value, data.evalType);

            break;
        }
    }

    return std::nullopt;
}

auto TranspositionTable::get_best_response(
    const Position& pos, const Move move) const -> std::optional<Move>
{
    return find(after_move(pos, move))
        .and_then(&TTData::bestMove);
}

void TranspositionTable::store(const Position& pos, const TTData& record)
{
    const auto key = static_cast<std::uint16_t>(pos.hash);

    const auto cluster = find_cluster(pos.hash);

    // each slot is loaded once, & the chosen one is written back as a whole. With several threads,
    // another one might write to the same cluster in between, which at worst loses one of the two
    // entries or stores the same position twice, but never leaves a torn entry
    auto save_to = [key, &record, gen = generation](Slot& slot, Entry entry) {
        entry.save(key, record, gen);
        slot.store(entry.pack(), std::memory_order::relaxed);
    };

    // an entry is considered more valuable if its replacement score is higher
    // (ie, we want to replace the entry with the lowest score)
    auto replacement_score = [gen = generation](const Entry& entry) {
        return entry.depth - entry.relative_age(gen);
    };

    // a single pass finds the entry for this position if there is one, else the first empty slot,
    // else the entry with the lowest replacement score
    Slot* empty { nullptr };
    Slot* replace { nullptr };
    Entry replaceEntry;

    for (auto& slot : cluster) {
        const auto bits = slot.load(std::memory_order::relaxed);

        if (not Entry::packed_occupied(bits)) {
            if (empty == nullptr)
                empty = &slot;

            continue;
        }

        const auto entry = Entry::unpack(bits);

        if (entry.key == key) {
            // keep the old evaluation if it was an exact one & the new one isn't,
            // or if the new evaluation is a lower depth than the old one. A new bound
            // at the same depth replaces an old bound, since it was searched with more
            // recent bounds & has a more recent best move.
            const bool isExact  = record.evalType == EvalType::Exact;
            const bool wasExact = entry.eval_type() == EvalType::Exact;

            const bool shouldReplace
                = record.searchedDepth > entry.searched_depth()
               or (isExact and not wasExact)
               or (record.searchedDepth == entry.searched_depth() and not wasExact);

            if (shouldReplace)
                save_to(slot, entry);

            return;
        }

        if (replace == nullptr or replacement_score(replaceEntry) > replacement_score(entry)) {
            replace      = &slot;
            replaceEntry = entry;
        }
    }

    if (empty != nullptr) {
        save_to(*empty, Entry { });
        return;
    }

    save_to(*replace, replaceEntry);
}

void TranspositionTable::prefetch(const Position& pos) const noexcept
{
    util::memory::prefetch(
        find_cluster(pos.hash).data());
}

} // namespace ben_bot
