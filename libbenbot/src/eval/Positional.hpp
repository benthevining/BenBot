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

#pragma once

#include <libbenbot/eval/DefaultWeights.hpp>
#include <libbenbot/eval/TaperedScore.hpp>
#include <libbenbot/eval/Weights.hpp>
#include <libchess/board/Bitboard.hpp>
#include <libchess/board/Fills.hpp>
#include <libchess/board/Masks.hpp>
#include <libchess/board/Pieces.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/AttackInfo.hpp>
#include <libchess/moves/Patterns.hpp>
#include <libchess/pieces/Colors.hpp>

namespace ben_bot::eval::detail {

using chess::board::Bitboard;
using chess::game::Position;
using chess::moves::AttackInfo;
using chess::pieces::Color;

namespace masks = chess::board::masks;

// The squares each side controls, as the center control, space & king zone terms count them.
// Pawn, knight & king attacks include squares occupied by friendly pieces, but slider attacks
// don't (the same squares that chess::moves::num_squares_attacked() counts).
struct SquareControl final {
    Bitboard white; // not including the king
    Bitboard black; // not including the king

    Bitboard whiteWithKing;
    Bitboard blackWithKing;
};

[[nodiscard, gnu::pure]] inline auto square_control(
    const Position& position, const AttackInfo& attacks) noexcept -> SquareControl
{
    auto side_control = [](const AttackInfo::Side& side, const chess::board::Pieces& pieces) {
        return side.pawns | side.knights
             | ((side.bishops | side.rooks | side.queens) & pieces.occupied.inverse());
    };

    const auto white = side_control(attacks.white, position.whitePieces);
    const auto black = side_control(attacks.black, position.blackPieces);

    return {
        .white         = white,
        .black         = black,
        .whiteWithKing = white | attacks.white.king,
        .blackWithKing = black | attacks.black.king
    };
}

template <typename Tracer>
[[nodiscard]] auto score_center_control(
    const Position& position, const SquareControl& control, Tracer& tracer) noexcept -> TaperedScore
{
    const auto whiteControls = static_cast<int>((masks::CENTER & control.white).count());
    const auto blackControls = static_cast<int>((masks::CENTER & control.black).count());

    tracer.add(Term::CenterControl, Color::White, whiteControls);
    tracer.add(Term::CenterControl, Color::Black, blackControls);

    const bool isWhite = position.is_white_to_move();

    const auto ourControl   = isWhite ? whiteControls : blackControls;
    const auto theirControl = isWhite ? blackControls : whiteControls;

    return DEFAULT_WEIGHTS.get(Term::CenterControl) * (ourControl - theirControl);
}

// a crude way to evaluate "space":
// we take each side's pawn rearfill, and look at how many more of those squares are controlled by that side than by their opponent
// this serves to discourage the engine from overextending, but also to incentivize expanding the pawn line to claim more space
template <typename Tracer>
[[nodiscard]] auto score_space(
    const Position& position, const SquareControl& control, Tracer& tracer) noexcept -> TaperedScore
{
    const auto behindWhitePawns = chess::board::fills::pawn_rear<Color::White>(position.whitePieces.pawns);
    const auto behindBlackPawns = chess::board::fills::pawn_rear<Color::Black>(position.blackPieces.pawns);

    const auto whiteSquares
        = static_cast<int>((behindWhitePawns & control.whiteWithKing).count())
        - static_cast<int>((behindWhitePawns & control.blackWithKing).count());

    const auto blackSquares
        = static_cast<int>((behindBlackPawns & control.blackWithKing).count())
        - static_cast<int>((behindBlackPawns & control.whiteWithKing).count());

    tracer.add(Term::Space, Color::White, whiteSquares);
    tracer.add(Term::Space, Color::Black, blackSquares);

    const bool isWhite = position.is_white_to_move();

    const auto ourSquares   = isWhite ? whiteSquares : blackSquares;
    const auto theirSquares = isWhite ? blackSquares : whiteSquares;

    return DEFAULT_WEIGHTS.get(Term::Space) * (ourSquares - theirSquares);
}

// the squares where a knight of the given side would be on an outpost: in the opponent's half
// of the board (ranks 4-6 for white, 3-5 for black), defended by one of our pawns, & where none
// of their pawns can ever attack it, since they're not on an adjacent file ahead of it
template <Color Side>
[[nodiscard, gnu::pure]] auto outpost_squares(
    const Position& position, const AttackInfo& attacks) noexcept -> Bitboard
{
    using chess::board::fills::pawn_front;
    using chess::moves::patterns::pawn_attacks;

    namespace ranks = masks::ranks;

    static constexpr auto OtherSide = chess::pieces::other_side<Side>();

    static constexpr auto outpostRanks = Side == Color::White
                                           ? (ranks::FOUR | ranks::FIVE | ranks::SIX)
                                           : (ranks::THREE | ranks::FOUR | ranks::FIVE);

    const auto theirPawns = position.pieces_for<OtherSide>().pawns;

    // every square that their pawns attack now, or could attack after advancing
    const auto theirPawnSpan = pawn_attacks<OtherSide>(theirPawns | pawn_front<OtherSide>(theirPawns));

    const auto ourPawnAttacks = Side == Color::White ? attacks.white.pawns : attacks.black.pawns;

    return outpostRanks & ourPawnAttacks & theirPawnSpan.inverse();
}

template <typename Tracer>
[[nodiscard]] auto score_knight_outposts(
    const Position& position, const AttackInfo& attacks, Tracer& tracer) noexcept -> TaperedScore
{
    const auto whiteOutposts = static_cast<int>(
        (position.whitePieces.knights & outpost_squares<Color::White>(position, attacks)).count());

    const auto blackOutposts = static_cast<int>(
        (position.blackPieces.knights & outpost_squares<Color::Black>(position, attacks)).count());

    tracer.add(Term::KnightOutpost, Color::White, whiteOutposts);
    tracer.add(Term::KnightOutpost, Color::Black, blackOutposts);

    const bool isWhite = position.is_white_to_move();

    const auto ourOutposts   = isWhite ? whiteOutposts : blackOutposts;
    const auto theirOutposts = isWhite ? blackOutposts : whiteOutposts;

    return DEFAULT_WEIGHTS.get(Term::KnightOutpost) * (ourOutposts - theirOutposts);
}

template <typename Tracer>
[[nodiscard]] auto score_positional(
    const Position& position, const AttackInfo& attacks, const SquareControl& control, Tracer& tracer) noexcept -> TaperedScore
{
    return score_center_control(position, control, tracer)
         + score_space(position, control, tracer)
         + score_knight_outposts(position, attacks, tracer);
}

} // namespace ben_bot::eval::detail
