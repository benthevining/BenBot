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

/** @file
    This file defines the search result type.
    @ingroup search
 */

#pragma once

#include <chrono>
#include <cstddef> // IWYU pragma: keep - for size_t;
#include <cstdint>
#include <libbenbot/eval/Score.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <optional>
#include <vector>

namespace chess::notation {
struct EPDPosition;
} // namespace chess::notation

namespace chess::uci::printing {
struct SearchInfo;
} // namespace chess::uci::printing

namespace ben_bot::search {

using chess::game::Position;
using chess::moves::Move;
using chess::moves::MoveList;
using std::chrono::milliseconds;
using std::size_t;

/** The results from a completed search.
    This struct can also represent a still-in-progress search (ie, an update
    on each iterative deepening iteration).
 */
struct [[nodiscard]] Result final {
    /** A single line found by the search. */
    struct Line final {
        /** The evaluation of the position resulting from playing this line's first move. */
        eval::Score score;

        /** The moves of this line. */
        MoveList pv;
    };

    /** The root position that was searched. */
    Position position;

    /** The total amount of time spent searching to produce this result.
        For depths greater than 1, this value is the duration of the entire
        search, including lower depths of the iterative deepening loop.
     */
    milliseconds duration { 0uz };

    /** The total depth that was searched.
        This value is the highest depth that was completed.
     */
    size_t depth { 0uz };

    /** The deepest depth reached by the quiescence search. */
    size_t qDepth { 0uz };

    /** The evaluation of the position resulting from playing the best move. */
    eval::Score score;

    /** Describes what kind of score ``score`` is. */
    enum class Bound : std::uint_least8_t {
        Exact, ///< The score is exact.
        Lower, ///< The score is a lower bound (the aspiration window failed high).
        Upper  ///< The score is an upper bound (the aspiration window failed low).
    };

    /** Whether ``score`` is exact or only a bound. Only the results reported through
        ``Callbacks::onWindowFail`` are bounds.
     */
    Bound bound { Bound::Exact };

    /** The principal variation found during the search. */
    MoveList pv;

    /** In MultiPV mode, the additional lines found by the search, ordered from best
        to worst. These do not include the principal variation, which is always stored
        in ``score`` and ``pv``. This is empty when not in MultiPV mode.
     */
    std::vector<Line> otherLines;

    /** The total number of nodes visited during this search. For depths greater
        than 1, this value includes nodes visited in shallower depths of the
        iterative deepening loop.
     */
    size_t nodesSearched { 0uz };

    /** The number of nodes for which a saved score from the transposition table
        could be used.
     */
    size_t transpositionTableHits { 0uz };

    /** Number of cutoffs due to alpha-beta. */
    size_t betaCutoffs { 0uz };

    /** The total number of static evaluations performed during the search. */
    size_t staticEvals { 0uz };

    /** Number of cutoffs due to mate distance pruning. */
    size_t mdpCutoffs { 0uz };

    /** The number of successful Syzygy tablebase probes. */
    size_t tbHits { 0uz };

    /** The approximate fraction of transposition table entries (permille) that
        were written to during this root search.
     */
    size_t hashfull { 0uz };

    /** Returns the best move found by this search. */
    [[nodiscard]] auto best_move() const -> Move { return pv.front(); }

    /** Returns the ponder move found by this search, if one exists. */
    [[nodiscard]] auto ponder_move() const -> std::optional<Move>
    {
        if (pv.size() < 2uz)
            return std::nullopt;

        return pv.at(1uz);
    }

    /** Returns the total number of lines in this result, including the principal variation. */
    [[nodiscard]] auto num_lines() const noexcept -> size_t { return otherLines.size() + 1uz; }

    /** Typedef for the libchess type used for printing UCI-formatted output. */
    using LibchessResult = chess::uci::printing::SearchInfo;

    /** Converts this object to the libchess type used for printing UCI-formatted output.

        @param includeDebugInfo If true, extra search statistics are included in the output.
        @param lineIdx The index of the line to convert. Index 0 is the principal variation,
        and indices greater than 0 refer to ``otherLines``. In MultiPV mode, the output's
        ``multiPV`` field is set to the 1-based line number.

        @see num_lines()
     */
    [[nodiscard]] auto to_libchess(bool includeDebugInfo, size_t lineIdx = 0uz) const -> LibchessResult;

    /** Fills the EPD position's operations with the search results and statistics
        from this result. All standard EPD operations that contain search-related
        statistics and information that correspond to fields of this structure are
        filled in or updated.
     */
    void fill_standard_epd_operations(
        chess::notation::EPDPosition& position) const;
};

} // namespace ben_bot::search
