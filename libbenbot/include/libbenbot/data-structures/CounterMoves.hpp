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
    This file defines the counter move table.
    @ingroup benbot_data_structures
 */

#pragma once

#include <array>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <libchess/moves/Move.hpp>
#include <utility>

namespace ben_bot {

using chess::moves::Move;
using std::size_t;

/** This structure stores the counter move heuristic's moves.

    For each move the opponent could have played (identified by its moving piece,
    including its color, and its to-square), this stores the last quiet move that
    caused a beta cutoff in reply to it. The move ordering puts a node's counter
    move just after the killer moves.

    A null previous move (from a null move, or at the root) has no counter move.

    @ingroup benbot_data_structures
 */
struct CounterMoves final {
    /** Clears all the stored moves. */
    void clear() noexcept { moves.fill(Move { }); }

    /** Stores ``move`` as the counter move to ``prevMove``.
        This does nothing if ``prevMove`` is null.

        @param prevMoverIsWhite Whether ``prevMove`` was played by white.
        @param prevMove The opponent's move that led to the node where ``move`` caused a cutoff.
        @param move The quiet move that caused the cutoff.
     */
    void store(const bool prevMoverIsWhite, const Move prevMove, const Move move) noexcept
    {
        if (prevMove.is_null())
            return;

        moves[piece_to_index(prevMoverIsWhite, prevMove)] = move;
    }

    /** Returns the counter move to ``prevMove``.
        This is a null move if ``prevMove`` is null, or if no counter move has been stored for it.
     */
    [[nodiscard]] auto get(const bool prevMoverIsWhite, const Move prevMove) const noexcept -> Move
    {
        if (prevMove.is_null())
            return Move { };

        return moves[piece_to_index(prevMoverIsWhite, prevMove)];
    }

private:
    static constexpr auto NUM_PIECE_TYPES { 6uz };

    // colored piece type & to-square
    static constexpr auto NUM_PIECE_TO { 2uz * NUM_PIECE_TYPES * 64uz };

    // white pieces are 0-5 & black pieces are 6-11. For castling the moving
    // piece is the king, and for promotions it's the pawn
    [[nodiscard]] static constexpr auto piece_to_index(const bool isWhite, const Move move) noexcept -> size_t
    {
        const auto coloredPiece = (isWhite ? 0uz : NUM_PIECE_TYPES)
                                + static_cast<size_t>(std::to_underlying(move.piece()));

        return (coloredPiece * 64uz) + static_cast<size_t>(move.to().index());
    }

    std::array<Move, NUM_PIECE_TO> moves { };
};

} // namespace ben_bot
