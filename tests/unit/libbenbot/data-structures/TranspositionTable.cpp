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

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <libbenbot/data-structures/TranspositionTable.hpp>
#include <libbenbot/search/Bounds.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/notation/Algebraic.hpp>
#include <libchess/notation/FEN.hpp>
#include <thread>
#include <vector>

inline constexpr auto TAGS { "[data-structures][TranspositionTable]" };

using ben_bot::TranspositionTable;
using ben_bot::TTData;
using chess::game::Position;
using EvalType = ben_bot::EvalType;

namespace notation = chess::notation;

static const Position startPos { };

TEST_CASE("Transposition table - find()", TAGS)
{
    static constexpr TTData record {
        .searchedDepth = 1uz,
        .eval          = 0,
        .evalType      = EvalType::Exact,
        .bestMove      = { }
    };

    const auto pos2 = notation::from_fen("8/8/4n3/2B1k1p1/3Pn3/2K5/5R2/8 b - - 0 1")
                          .value();

    TranspositionTable table;

    REQUIRE_FALSE(table.find(startPos));
    REQUIRE_FALSE(table.find(pos2));

    table.store(startPos, record);

    REQUIRE(table.find(startPos));
    REQUIRE_FALSE(table.find(pos2));

    table.store(pos2, record);

    REQUIRE(table.find(startPos));
    REQUIRE(table.find(pos2));

    table.clear();

    REQUIRE_FALSE(table.find(startPos));
    REQUIRE_FALSE(table.find(pos2));
}

TEST_CASE("Transposition table - get_best_response()", TAGS)
{
    const auto ourMove = notation::from_alg(startPos, "Nf3").value();

    const auto theirMove = notation::from_alg(
        chess::game::after_move(startPos, ourMove), "Nf6")
                               .value();

    TranspositionTable table;

    REQUIRE_FALSE(table.get_best_response(startPos, ourMove));

    table.store(startPos,
        { .searchedDepth = 2uz,
            .eval        = 0,
            .evalType    = EvalType::Exact,
            .bestMove    = ourMove });

    REQUIRE_FALSE(table.get_best_response(startPos, ourMove));

    table.store(
        chess::game::after_move(startPos, ourMove),
        { .searchedDepth = 1uz,
            .eval        = 0,
            .evalType    = EvalType::Exact,
            .bestMove    = theirMove });

    const auto bestResponse = table.get_best_response(startPos, ourMove);

    REQUIRE(bestResponse);
    REQUIRE(*bestResponse == theirMove);
}

TEST_CASE("Transposition table - probe_eval()", TAGS)
{
    static constexpr auto DEPTH = 2uz;
    static constexpr auto ALPHA = -2;
    static constexpr auto BETA  = 2;
    static constexpr auto EVAL  = 1;

    static constexpr ben_bot::search::Bounds BOUNDS {
        .alpha = { ALPHA },
        .beta  = { BETA }
    };

    TranspositionTable table;

    REQUIRE_FALSE(table.probe_eval(startPos, DEPTH, BOUNDS, 0uz));

    SECTION("Exact eval stored")
    {
        table.store(startPos,
            { .searchedDepth = DEPTH,
                .eval        = EVAL,
                .evalType    = EvalType::Exact,
                .bestMove    = { } });

        const auto probed = table.probe_eval(startPos, DEPTH, BOUNDS, 0uz);

        REQUIRE(probed);

        const auto [eval, type] = probed.value();

        REQUIRE(type == EvalType::Exact);
        REQUIRE(eval == EVAL);
    }

    SECTION("Alpha cutoff stored")
    {
        table.store(startPos,
            { .searchedDepth = DEPTH,
                .eval        = EVAL,
                .evalType    = EvalType::Alpha,
                .bestMove    = { } });

        SECTION("Probing with alpha that doesn't cutoff")
        {
            static constexpr auto SEARCH_ALPHA = EVAL + 1;

            auto thisBounds  = BOUNDS;
            thisBounds.alpha = { SEARCH_ALPHA };

            const auto probed = table.probe_eval(startPos, DEPTH, thisBounds, 0uz);

            REQUIRE(probed);

            const auto [eval, type] = probed.value();

            REQUIRE(type == EvalType::Alpha);

            // the search is fail-soft, so the stored upper bound is returned, not alpha
            REQUIRE(eval == EVAL);
        }

        SECTION("Probing with alpha that causes cutoff")
        {
            auto thisBounds  = BOUNDS;
            thisBounds.alpha = { EVAL - 1 };

            REQUIRE_FALSE(table.probe_eval(startPos, DEPTH, thisBounds, 0uz));
        }
    }

    SECTION("Beta cutoff stored")
    {
        table.store(startPos,
            { .searchedDepth = DEPTH,
                .eval        = EVAL,
                .evalType    = EvalType::Beta,
                .bestMove    = { } });

        SECTION("Probing with beta that doesn't cutoff")
        {
            static constexpr auto SEARCH_BETA = EVAL - 1;

            auto thisBounds = BOUNDS;
            thisBounds.beta = { SEARCH_BETA };

            const auto probed = table.probe_eval(startPos, DEPTH, thisBounds, 0uz);

            REQUIRE(probed);

            const auto [eval, type] = probed.value();

            REQUIRE(type == EvalType::Beta);

            // the search is fail-soft, so the stored lower bound is returned, not beta
            REQUIRE(eval == EVAL);
        }

        SECTION("Probing with beta that causes cutoff")
        {
            auto thisBounds = BOUNDS;
            thisBounds.beta = { EVAL + 1 };

            REQUIRE_FALSE(table.probe_eval(startPos, DEPTH, thisBounds, 0uz));
        }
    }

    SECTION("Mate score stored")
    {
        using ben_bot::eval::Score;

        // mated 5 plies from the root, stored at a node 2 plies from the root
        static constexpr auto MATE_PLY  = 5uz;
        static constexpr auto STORE_PLY = 2uz;

        table.store(startPos,
            { .searchedDepth = DEPTH,
                .eval        = Score::mate(MATE_PLY).to_tt(STORE_PLY),
                .evalType    = EvalType::Exact,
                .bestMove    = { } });

        // probing the same position at a different ply preserves the distance to mate
        for (auto probePly = 0uz; probePly <= 10uz; ++probePly) {
            const auto probed = table.probe_eval(startPos, DEPTH, BOUNDS, probePly);

            REQUIRE(probed);

            const auto [eval, type] = probed.value();

            REQUIRE(type == EvalType::Exact);
            REQUIRE(Score { eval } == Score::mate(probePly + (MATE_PLY - STORE_PLY)));
        }
    }
}

TEST_CASE("Transposition table - store() overwriting rules", TAGS)
{
    TranspositionTable table;

    static constexpr TTData oldRecord {
        .searchedDepth = 6uz,
        .eval          = 2,
        .evalType      = EvalType::Exact,
        .bestMove      = { }
    };

    table.store(startPos, oldRecord);

    REQUIRE(*table.find(startPos) == oldRecord);

    SECTION("Old eval kept if it's a greater depth than the new one")
    {
        static constexpr TTData newRecord {
            .searchedDepth = oldRecord.searchedDepth - 1uz,
            .eval          = 4,
            .evalType      = EvalType::Exact,
            .bestMove      = { }
        };

        table.store(startPos, newRecord);

        REQUIRE(*table.find(startPos) == oldRecord);
    }

    SECTION("Old eval kept if it was an exact one & the new one isn't")
    {
        SECTION("Writing an alpha cutoff")
        {
            static constexpr TTData newRecord {
                .searchedDepth = oldRecord.searchedDepth,
                .eval          = -6,
                .evalType      = EvalType::Alpha,
                .bestMove      = { }
            };

            table.store(startPos, newRecord);

            REQUIRE(*table.find(startPos) == oldRecord);
        }

        SECTION("Writing a beta cutoff")
        {
            static constexpr TTData newRecord {
                .searchedDepth = oldRecord.searchedDepth,
                .eval          = 6,
                .evalType      = EvalType::Beta,
                .bestMove      = { }
            };

            table.store(startPos, newRecord);

            REQUIRE(*table.find(startPos) == oldRecord);
        }
    }
}

TEST_CASE("Transposition table - store() keeps the best move on a fail-low", TAGS)
{
    const auto oldMove = notation::from_alg(startPos, "e4").value();

    TranspositionTable table;

    table.store(startPos,
        { .searchedDepth = 4uz,
            .eval        = 50,
            .evalType    = EvalType::Beta,
            .bestMove    = oldMove });

    SECTION("A fail-low with no best move keeps the old one")
    {
        table.store(startPos,
            { .searchedDepth = 5uz,
                .eval        = -20,
                .evalType    = EvalType::Alpha,
                .bestMove    = { } });

        const auto record = table.find(startPos);

        REQUIRE(record);
        REQUIRE(record->searchedDepth == 5uz);
        REQUIRE(record->evalType == EvalType::Alpha);
        REQUIRE(record->bestMove == oldMove);
    }

    SECTION("A new best move replaces the old one")
    {
        const auto newMove = notation::from_alg(startPos, "d4").value();

        table.store(startPos,
            { .searchedDepth = 5uz,
                .eval        = 30,
                .evalType    = EvalType::Exact,
                .bestMove    = newMove });

        REQUIRE(table.find(startPos)->bestMove == newMove);
    }

    SECTION("A different position doesn't get the old best move")
    {
        const auto otherPos = chess::game::after_move(startPos, oldMove);

        table.store(otherPos,
            { .searchedDepth = 5uz,
                .eval        = -20,
                .evalType    = EvalType::Alpha,
                .bestMove    = { } });

        REQUIRE_FALSE(table.find(otherPos)->bestMove.has_value());
    }
}

namespace {
// every field is derived from the lowest 16 bits of the hash, which are the key that the
// table stores. So any entry found for a key must have exactly these values, whichever
// position (with the same key) wrote it, unless an entry was torn by two threads at once
[[nodiscard]] auto record_for_key(const std::uint16_t key) -> TTData
{
    using chess::board::Square;
    using PieceType = chess::pieces::Type;

    return {
        .searchedDepth = 1uz + (key % 64uz),
        .eval          = static_cast<ben_bot::eval::Value>((key % 2000) - 1000),
        .evalType      = static_cast<EvalType>(key % 3),
        .bestMove      = chess::moves::Move {
            Square::from_index(static_cast<chess::board::BitboardIndex>(key % 64)),
            Square::from_index(static_cast<chess::board::BitboardIndex>((key / 64) % 64)),
            PieceType::Queen }
    };
}
} // namespace

TEST_CASE("Transposition table - entries aren't torn by concurrent stores & finds", TAGS)
{
    // a small table, so that the threads keep writing to the same clusters
    TranspositionTable table;
    table.resize(1uz);

    std::atomic_size_t numMismatches { 0uz };
    std::atomic_size_t numFound { 0uz };

    {
        static constexpr auto NUM_THREADS { 8uz };

        // std::thread rather than std::jthread, since Apple's libc++ on macos-15 doesn't have jthread
        std::vector<std::thread> threads;

        for (auto threadIdx = 0uz; threadIdx < NUM_THREADS; ++threadIdx) {
            threads.emplace_back([threadIdx, &table, &numMismatches, &numFound] {
                static constexpr auto NUM_OPERATIONS { 200'000uz };

                Position pos;

                // a simple LCG, seeded differently for each thread
                auto state = static_cast<std::uint64_t>(threadIdx + 1uz) * UINT64_C(0x9E3779B97F4A7C15);

                // each position is stored, then looked up again, by which time other threads may
                // have written to the same cluster
                for (auto i = 0uz; i < NUM_OPERATIONS; ++i) {
                    if (i % 2uz == 0uz)
                        state = (state * UINT64_C(6364136223846793005)) + UINT64_C(1442695040888963407);

                    pos.hash = state;

                    const auto expected = record_for_key(static_cast<std::uint16_t>(state));

                    if (i % 2uz == 0uz) {
                        table.store(pos, expected);
                        continue;
                    }

                    if (const auto found = table.find(pos)) {
                        numFound.fetch_add(1uz, std::memory_order::relaxed);

                        if (found->searchedDepth != expected.searchedDepth
                            or found->eval != expected.eval
                            or found->evalType != expected.evalType
                            or found->bestMove != expected.bestMove) {
                            numMismatches.fetch_add(1uz, std::memory_order::relaxed);
                        }
                    }
                }
            });
        }

        for (auto& thread : threads)
            thread.join();
    }

    REQUIRE(numFound.load() > 0uz);
    REQUIRE(numMismatches.load() == 0uz);
}
