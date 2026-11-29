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
// each entry is packed into one 64-bit atomic, so that entries can't be torn when several threads
// read & write the table at once. Relaxed loads & stores of these are plain moves on x86-64 & arm64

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

// entries store the searched depth + 1 in 8 bits
static_assert(search::MAX_DEPTH + 1uz <= std::numeric_limits<std::uint8_t>::max());

inline constexpr auto GENERATION_DELTA = 8uz;
inline constexpr auto GENERATION_CYCLE = 255uz + GENERATION_DELTA;

struct TranspositionTable::Entry final {
    std::uint16_t key { UINT16_C(0) }; // the lowest 16 bits of the position's Zobrist key

    Move move;

    eval::Value eval { 0 };

    // the searched depth + 1, so that empty slots can be marked with a depth of 0. Nodes
    // searched with a depth of 0 (whose children go into the quiescence search) are the
    // most common nodes stored, so we can't just leave them out.
    std::uint8_t depth { UINT8_C(0) };

    // the generation is in the highest 5 bits (it steps by GENERATION_DELTA), & the eval type
    // is in the lowest 2
    std::uint8_t genBound { UINT8_C(0) };

    [[nodiscard]] static auto load(const Slot& slot) noexcept -> Entry
    {
        return std::bit_cast<Entry>(slot.load(std::memory_order::relaxed));
    }

    void store(Slot& slot) const noexcept
    {
        slot.store(std::bit_cast<std::uint64_t>(*this), std::memory_order::relaxed);
    }

    [[nodiscard]] auto occupied() const noexcept -> bool
    {
        return std::cmp_greater(depth, 0);
    }

    [[nodiscard]] auto searched_depth() const noexcept -> size_t
    {
        assert(occupied());

        return depth - 1uz;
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

    void save(
        const std::uint16_t keyToUse,
        const TTData&       data,
        const std::uint8_t  gen) noexcept
    {
        // a fail-low has no best move. If this entry is already for the same position, keep
        // the best move it has, since that's still our best guess for move ordering
        if (data.bestMove.has_value() or keyToUse != key)
            move = data.bestMove.value_or(Move { });

        // a deeper search would wrap around in the 8 bits we store it in
        assert(data.searchedDepth <= search::MAX_DEPTH);

        key      = keyToUse;
        depth    = static_cast<std::uint_least8_t>(data.searchedDepth + 1uz);
        genBound = static_cast<std::uint8_t>(gen | std::to_underlying(data.evalType));
        eval     = static_cast<std::int16_t>(data.eval);
    }

private:
    static constexpr auto GENERATION_MASK = 248uz; // highest 5 bits
    static constexpr auto EVAL_TYPE_MASK  = 3uz;   // lowest 2 bits
};

static_assert(GENERATION_DELTA > TranspositionTable::MAX_EVAL_TYPE,
    "The generation & eval type must fit in the same byte without overlapping");

// this isn't util::memory::CacheLineSize, because that's 128 bytes on Apple silicon & 64 on x86. The
// number of entries per cluster changes which entries get replaced, so the search (& bench) would
// be different on different platforms
inline constexpr auto ClusterSize = 64uz;

struct alignas(ClusterSize) TranspositionTable::Cluster final {
    static constexpr auto NumRecords = ClusterSize / sizeof(Slot);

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
        sizeof(Entry) == sizeof(Slot),
        "TranspositionTable::Entry should pack into exactly one slot!");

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
            Entry { }.store(slot);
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
                    const auto entry = Entry::load(slot);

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
        if (const auto entry = Entry::load(slot);
            entry.occupied() and entry.key == key) {
            return entry.read();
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
    std::array<Entry, Cluster::NumRecords> entries;

    std::ranges::transform(cluster, entries.begin(), &Entry::load);

    auto save_to = [&cluster, &entries, key, &record, gen = generation](const size_t idx) {
        auto entry = entries.at(idx);
        entry.save(key, record, gen);
        entry.store(cluster[idx]);
    };

    // check if this position is already present in this cluster
    if (const auto it = std::ranges::find_if(entries,
            [key](const Entry& entry) { return entry.occupied() and entry.key == key; });
        it != entries.end()) {
        // keep the old evaluation if it was an exact one & the new one isn't,
        // or if the new evaluation is a lower depth than the old one. A new bound
        // at the same depth replaces an old bound, since it was searched with more
        // recent bounds & has a more recent best move.
        const bool isExact  = record.evalType == EvalType::Exact;
        const bool wasExact = it->eval_type() == EvalType::Exact;

        const bool shouldReplace
            = record.searchedDepth > it->searched_depth()
           or (isExact and not wasExact)
           or (record.searchedDepth == it->searched_depth() and not wasExact);

        if (shouldReplace)
            save_to(static_cast<size_t>(std::distance(entries.begin(), it)));

        return;
    }

    // check for empty slot
    if (const auto it = std::ranges::find_if(entries,
            [](const Entry& entry) { return not entry.occupied(); });
        it != entries.end()) {
        save_to(static_cast<size_t>(std::distance(entries.begin(), it)));
        return;
    }

    // choose one of the entries in this cluster to overwrite
    // an entry is considered more valuable if its replacement score is higher
    // (ie, we want to replace the entry with the lowest score)
    auto replacement_score = [gen = generation](const Entry& entry) {
        return entry.depth - entry.relative_age(gen);
    };

    auto replace = 0uz;

    for (auto idx = 1uz; idx < entries.size(); ++idx)
        if (replacement_score(entries.at(replace)) > replacement_score(entries.at(idx)))
            replace = idx;

    save_to(replace);
}

void TranspositionTable::prefetch(const Position& pos) const noexcept
{
    util::memory::prefetch(
        find_cluster(pos.hash).data());
}

} // namespace ben_bot
