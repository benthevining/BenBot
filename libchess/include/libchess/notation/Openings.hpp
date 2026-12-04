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
    This file provides an openings classifier, which names the opening of a game &
    gives its ECO (Encyclopaedia of Chess Openings) code.

    The openings data comes from @cite lichess_chess_openings & is embedded into libchess.
    It is only parsed the first time one of these functions is called.

    @ingroup notation
 */

#pragma once

#include <expected>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/notation/PGN.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace chess::notation {

using game::Position;

/** A named opening line.

    The strings in this struct refer to static data embedded into libchess,
    so they remain valid for the lifetime of the program.

    @ingroup notation
    @see classify_opening(), find_opening()
 */
struct Opening final {
    /** The ECO code of this opening, such as "C60". */
    std::string_view eco;

    /** The name of this opening, such as "Ruy Lopez" or
        "Sicilian Defense: Najdorf Variation".
     */
    std::string_view name;

    /** The moves of this opening line from the standard starting position,
        as SAN movetext, such as "1. e4 e5 2. Nf3 Nc6 3. Bb5".
     */
    std::string_view pgn;

    /** Plays this opening's moves from the standard starting position &
        returns the position that is reached.

        If any of the moves can't be parsed, or are illegal, returns an
        explanatory error string.
     */
    [[nodiscard]] auto get_position() const -> std::expected<Position, std::string>;
};

/** Returns every opening line known to the classifier, in the order of
    their ECO codes.

    @ingroup notation
    @relates Opening
 */
[[nodiscard]] auto get_all_openings() -> std::span<const Opening>;

/** Looks up the opening that reaches the given position.

    Positions are matched by their Zobrist hashes, so a position reached by a
    different move order (a transposition) is also found. Returns ``nullopt``
    if the position isn't the end of any known opening line.

    @ingroup notation
    @relates Opening
    @see classify_opening()
 */
[[nodiscard]] auto find_opening(const Position& position) -> std::optional<Opening>;

/** Classifies a sequence of moves played from the given starting position.

    This returns the opening of the deepest (latest) position along the moves
    that matches a known opening line. Positions after the game left known
    theory don't affect the result. Returns ``nullopt`` if no position along
    the moves matches a known opening.

    @ingroup notation
    @relates Opening
    @see find_opening()
 */
[[nodiscard]] auto classify_opening(
    const Position& startingPosition, std::span<const moves::Move> moves)
    -> std::optional<Opening>;

/** Classifies the main line of the given game.

    @ingroup notation
    @relates Opening
    @see fill_opening_tags()
 */
[[nodiscard]] auto classify_opening(const GameRecord& game) -> std::optional<Opening>;

/** Classifies the given game & fills in its ``ECO`` & ``Opening`` metadata tags.
    Tags that already have a value are left unchanged.

    Returns true if the game's opening was classified.

    @ingroup notation
    @relates GameRecord
    @see classify_opening()
 */
auto fill_opening_tags(GameRecord& game) -> bool;

} // namespace chess::notation
