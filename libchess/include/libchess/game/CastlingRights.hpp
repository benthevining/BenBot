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
    This file defines the CastlingRights struct.
    @ingroup game
 */

#pragma once

#include <libchess/board/File.hpp>
#include <libchess/board/Rank.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/pieces/Colors.hpp>
#include <libchess/pieces/PieceTypes.hpp>

namespace chess::game {

using board::File;
using board::Rank;
using moves::Move;
using pieces::Color;
using PieceType = pieces::Type;

/** This struct encapsulates one side's castling rights.

    To support Chess960, the files that the castling rooks start on are stored
    alongside the rights themselves. In standard chess these are always the H
    & A files. The rook files are kept even after the castling rights are lost.

    @ingroup game
 */
struct CastlingRights final {
    /** True if kingside (or "short") castling is available. */
    bool kingside { true };

    /** True if queenside (or "long") castling is available. */
    bool queenside { true };

    /** The file of the rook that castles kingside. */
    File kingsideRookFile { File::H };

    /** The file of the rook that castles queenside. */
    File queensideRookFile { File::A };

    /** Returns true if the two sets of castling rights are identical. */
    [[nodiscard]] constexpr auto operator==(const CastlingRights&) const noexcept -> bool = default;

    /** Called when the king moves.
        Moving the king loses castling rights for both directions.
     */
    constexpr void king_moved() noexcept;

    /** Called when a rook moves.
        Moving a rook loses castling rights to that side.

        @param isKingside Should be true if the move's ``from`` square is on the kingside.
     */
    constexpr void rook_moved(bool isKingside) noexcept;

    /** Called when a rook on our back rank moves (or is captured) in a Chess960 game.
        Moving a castling rook loses castling rights to that side.

        @param file The file the rook moved from.
     */
    constexpr void chess960_rook_moved(File file) noexcept;

    /** Call this any time a move is made by this side to update the castling rights. */
    constexpr void our_move(Move move) noexcept;

    /** Call this any time the opponent makes a move to update the castling rights.
        An opponent's move can remove castling rights if they capture a rook.

        @tparam Side The color that this castling rights object represents.
     */
    template <Color Side>
    constexpr void their_move(Move move) noexcept;

    /** Like ``our_move()``, but for Chess960 games, where the castling rooks may start
        on any file.

        @tparam Side The color that this castling rights object represents.
     */
    template <Color Side>
    constexpr void chess960_our_move(Move move) noexcept;

    /** Like ``their_move()``, but for Chess960 games, where the castling rooks may start
        on any file.

        @tparam Side The color that this castling rights object represents.
     */
    template <Color Side>
    constexpr void chess960_their_move(Move move) noexcept;

    /** Returns true if castling either direction is possible. */
    [[nodiscard]] constexpr auto either() const noexcept -> bool { return kingside or queenside; }

    /** Returns true if neither castling direction is available. */
    [[nodiscard]] constexpr auto neither() const noexcept -> bool { return not either(); }

    /** Returns true if the available castling rights use the standard rook files
        (H for kingside & A for queenside).
     */
    [[nodiscard]] constexpr auto has_standard_rook_files() const noexcept -> bool
    {
        return (not kingside or kingsideRookFile == File::H)
           and (not queenside or queensideRookFile == File::A);
    }
};

/*
                         ___                           ,--,
      ,---,            ,--.'|_                ,--,   ,--.'|
    ,---.'|            |  | :,'             ,--.'|   |  | :
    |   | :            :  : ' :             |  |,    :  : '    .--.--.
    |   | |   ,---.  .;__,'  /    ,--.--.   `--'_    |  ' |   /  /    '
  ,--.__| |  /     \ |  |   |    /       \  ,' ,'|   '  | |  |  :  /`./
 /   ,'   | /    /  |:__,'| :   .--.  .-. | '  | |   |  | :  |  :  ;_
.   '  /  |.    ' / |  '  : |__  \__\/: . . |  | :   '  : |__ \  \    `.
'   ; |:  |'   ;   /|  |  | '.'| ," .--.; | '  : |__ |  | '.'| `----.   \
|   | '/  ''   |  / |  ;  :    ;/  /  ,.  | |  | '.'|;  :    ;/  /`--'  /__  ___  ___
|   :    :||   :    |  |  ,   /;  :   .'   \;  :    ;|  ,   /'--'.     /  .\/  .\/  .\
 \   \  /   \   \  /    ---`-' |  ,     .-./|  ,   /  ---`-'   `--'---'\  ; \  ; \  ; |
  `----'     `----'             `--`---'     ---`-'                     `--" `--" `--"

 */

constexpr void CastlingRights::king_moved() noexcept
{
    kingside  = false;
    queenside = false;
}

constexpr void CastlingRights::rook_moved(const bool isKingside) noexcept
{
    // if the rook wasn't already on its starting square, then the castling rights
    // to that side would've already been lost, so we can tell if any rook move
    // should lose castling rights to that side with a simple boolean indicating
    // if the move's from square is on the kingside

    kingside  = kingside and not isKingside;
    queenside = queenside and isKingside;
}

constexpr void CastlingRights::chess960_rook_moved(const File file) noexcept
{
    // if the rook wasn't already on its starting square, then the castling rights
    // to that side would've already been lost, so we only need to check the file

    kingside  = kingside and (file != kingsideRookFile);
    queenside = queenside and (file != queensideRookFile);
}

constexpr void CastlingRights::our_move(const Move move) noexcept
{
    switch (move.piece()) {
        case PieceType::King  : king_moved(); return;
        case PieceType::Rook  : rook_moved(move.from().is_kingside()); return;
        case PieceType::Pawn  : [[fallthrough]];
        case PieceType::Knight: [[fallthrough]];
        case PieceType::Bishop: [[fallthrough]];
        case PieceType::Queen : [[fallthrough]];
        default               : return;
    }
}

template <Color Side>
constexpr void CastlingRights::their_move(const Move move) noexcept
{
    // we want to mark castling rights as lost when a rook is captured
    // we simply test if the move's to square is the rook's starting position,
    // since the rook either must've been there (in which case this move is a
    // rook capture), or must've already moved (meaning the rights to that side
    // must've already been lost)

    static constexpr auto backRank = board::back_rank_for(Side);

    const auto [file, rank] = move.to();

    if (rank != backRank)
        return;

    kingside  = kingside and (file != File::H);
    queenside = queenside and (file != File::A);
}

template <Color Side>
constexpr void CastlingRights::chess960_our_move(const Move move) noexcept
{
    static constexpr auto backRank = board::back_rank_for(Side);

    switch (move.piece()) {
        case PieceType::King: king_moved(); return;
        case PieceType::Rook:
            if (move.from().rank == backRank)
                chess960_rook_moved(move.from().file);
            return;
        case PieceType::Pawn  : [[fallthrough]];
        case PieceType::Knight: [[fallthrough]];
        case PieceType::Bishop: [[fallthrough]];
        case PieceType::Queen : [[fallthrough]];
        default               : return;
    }
}

template <Color Side>
constexpr void CastlingRights::chess960_their_move(const Move move) noexcept
{
    static constexpr auto backRank = board::back_rank_for(Side);

    const auto [file, rank] = move.to();

    if (rank != backRank)
        return;

    chess960_rook_moved(file);
}

} // namespace chess::game
