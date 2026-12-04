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
    This file defines the search worker struct.
    @ingroup search
 */

#pragma once

#include <libbenbot/data-structures/ContinuationHistory.hpp>
#include <libbenbot/data-structures/CorrectionHistory.hpp>
#include <libbenbot/data-structures/HistoryTable.hpp>
#include <libbenbot/data-structures/KillerMoves.hpp>
#include <libbenbot/data-structures/PawnTable.hpp>
#include <memory>

namespace ben_bot::search {

/** This struct holds the state that each searching thread needs its own copy of.
    Everything else that a search uses, like the position, the options & the
    transposition table, is shared between threads & stays in the ``Context``.

    @ingroup search
 */
struct Worker final {
    /** Clears the killer moves, the history heuristic tables & the correction history. */
    void clear_history()
    {
        killerMoves.clear();
        history->clear();
        continuationHistory->clear();
        correctionHistory->clear();
    }

    /** The pawn hash table. */
    PawnTable pawnTable;

    /** The killer moves. */
    KillerMoves killerMoves;

    /** The history heuristic table.
        This is on the heap, so that a worker doesn't take up too much space on
        the stack of whichever thread creates it.
     */
    std::unique_ptr<HistoryTable> history { std::make_unique<HistoryTable>() };

    /** The continuation history table.
        This is about 1.1 MiB, so it must never be on the stack.
     */
    std::unique_ptr<ContinuationHistory> continuationHistory { std::make_unique<ContinuationHistory>() };

    /** The pawn & non-pawn correction history tables.
        These are 192 KiB, so they're on the heap too.
     */
    std::unique_ptr<CorrectionHistories> correctionHistory { std::make_unique<CorrectionHistories>() };
};

} // namespace ben_bot::search
