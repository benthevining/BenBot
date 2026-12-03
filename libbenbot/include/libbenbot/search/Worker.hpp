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
#include <libbenbot/data-structures/CounterMoves.hpp>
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
    /** Clears the killer moves, the counter moves & the history heuristic tables. */
    void clear_history()
    {
        killerMoves.clear();
        counterMoves.clear();
        history->clear();
        continuationHistory->clear();
    }

    /** The pawn hash table. */
    PawnTable pawnTable;

    /** The killer moves. */
    KillerMoves killerMoves;

    /** The counter moves. */
    CounterMoves counterMoves;

    /** The history heuristic table.
        This is on the heap, so that a worker doesn't take up too much space on
        the stack of whichever thread creates it.
     */
    std::unique_ptr<HistoryTable> history { std::make_unique<HistoryTable>() };

    /** The continuation history table.
        This is about 1.1 MiB, so it must never be on the stack.
     */
    std::unique_ptr<ContinuationHistory> continuationHistory { std::make_unique<ContinuationHistory>() };
};

} // namespace ben_bot::search
