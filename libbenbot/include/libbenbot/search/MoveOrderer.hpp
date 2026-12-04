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
    This file defines the move orderer.
    @ingroup search
 */

#pragma once

#include <cstdint>
#include <libchess/moves/Move.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <optional>
#include <span>

namespace chess::game {
struct Position;
} // namespace chess::game

namespace ben_bot {
class TranspositionTable;
struct HistoryTable;
struct ContinuationHistory;
} // namespace ben_bot

namespace ben_bot::search {

using chess::game::Position;
using chess::moves::Move;

/** This class orders the moves of a search node, so that the moves most likely
    to be best are searched first.

    Each move is scored once, by its category (see Category) & then by heuristics
    within it, like the captured piece & the history tables. The moves are then
    sorted in place by that score, highest first.

    The orderer only reads the tables it's given, & never updates them.

    @ingroup search
 */
class MoveOrderer final {
public:
    /** The categories of moves, in roughly the order they're searched.

        The TT move always goes first, good captures always go before every other
        category, & bad captures always go last. Killers & quiets can overlap a bit,
        since bonuses (like for giving check, or for the resulting position being stored
        as a PV node in the transposition table) can move a quiet ahead of a killer.
     */
    enum class Category : std::uint8_t {
        TTMove,      ///< The best move stored in the transposition table.
        GoodCapture, ///< A capture that doesn't lose material by SEE.
        Killer,      ///< A quiet move that caused a cutoff at the same ply in a sibling node.
        Quiet,       ///< Any other non-capture, including promotions that don't capture.
        BadCapture   ///< A capture that loses material by SEE.
    };

    /** What the orderer needs to know about the node being searched. */
    struct Node final {
        /** The best move stored in the transposition table for this position, if any. */
        std::optional<Move> ttMove;

        /** The killer moves for this node's ply. */
        std::span<const Move> killers;

        /** The move that led to this position, played by the opponent.
            This is a null move if there isn't one.
         */
        Move prevMove { };

        /** The move 1 ply before prevMove, played by the side to move.
            This is a null move if there isn't one.
         */
        Move ownPrevMove { };
    };

    /** Creates a move orderer that reads the given tables. */
    MoveOrderer(
        const TranspositionTable&  table,
        const HistoryTable&        hist,
        const ContinuationHistory& contHist) noexcept
        : transTable { table }
        , history { hist }
        , continuationHistory { contHist }
    {
    }

    /** Sorts the legal moves of a node of the main search, best first. */
    void order(const Position& position, std::span<Move> moves, const Node& node) const;

    /** Sorts the captures of a quiescence search node, best first.
        These are ordered by the value of the captured piece, then the capture history.
     */
    void order_captures(const Position& position, std::span<Move> moves) const;

    /** Returns the category of the given legal move.
        This runs a static exchange evaluation for captures.
     */
    [[nodiscard]] static auto categorize(const Position& position, Move move, const Node& node) -> Category;

private:
    const TranspositionTable&  transTable;          // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
    const HistoryTable&        history;             // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
    const ContinuationHistory& continuationHistory; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
};

/** Returns the type of piece the given capture takes, which is a pawn for en passant.

    @ingroup search
 */
[[nodiscard]] auto captured_type(const Position& position, Move move) noexcept
    -> chess::pieces::Type;

} // namespace ben_bot::search
