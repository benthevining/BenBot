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
    This file provides functions for parsing and writing PGN @cite Edwards_1994 files.
    @ingroup notation
 */

#pragma once

#include <cstddef> // IWYU pragma: keep - for size_t
#include <cstdint> // IWYU pragma: keep - for std::uint_least8_t
#include <expected>
#include <libchess/game/Position.hpp>
#include <libchess/game/Result.hpp>
#include <libchess/moves/Move.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace chess::notation {

using game::Position;
using std::string;

/** PGN @cite Edwards_1994 NAG glyphs are represented by their numeric codes.
    This enumeration lists many of the standard NAGs (but not all of them).

    @ingroup notation
 */
enum class NAG : std::uint_least8_t {
    Null                   = 0,  ///< A null annotation. Provided for usage as a placeholder value; should not appear in PGN files and has no typographic representation.
    Good                   = 1,  ///< A good move, typically displayed as ``!``.
    Brilliant              = 3,  ///< A brilliant move, typically displayed as ``!!``.
    Inaccuracy             = 2,  ///< A mistake, typically displayed as ``?``.
    Blunder                = 4,  ///< A blunder, typically displayed as ``??``.
    Interesting            = 5,  ///< A speculative or interesting move, typically displayed as ``!?``.
    Dubious                = 6,  ///< A questionable or dubious move, typically displayed as ``?!``.
    Forced                 = 7,  ///< A forced or only move, typically displayed as a white square.
    Drawish                = 10, ///< Indicates that the position is drawish or double-sided, typically displayed as ``=``.
    Unclear                = 13, ///< Indicates that the position is unclear, typically displayed as an infinity symbol.
    WhiteSlightAdvantage   = 14, ///< Indicates that white has a slight advantage in this position.
    WhiteModerateAdvantage = 16, ///< Indicates that white has a moderate advantage in this position.
    WhiteDecisiveAdvantage = 18, ///< Indicates that white has a decisive advantage in this position.
    WhiteCrushingAdvantage = 20, ///< Indicates that white has a crushing advantage in this position (black should resign).
    BlackSlightAdvantage   = 15, ///< Indicates that black has a slight advantage in this position.
    BlackModerateAdvantage = 17, ///< Indicates that black has a moderate advantage in this position.
    BlackDecisiveAdvantage = 19, ///< Indicates that black has a decisive advantage in this position.
    BlackCrushingAdvantage = 21, ///< Indicates that black has a crushing advantage in this position (white should resign).
    WhiteZugzwang          = 22, ///< Indicates that white is in Zugzwang in this position.
    BlackZugzwang          = 23, ///< Indicates that black is in Zugzwang in this position.
    WhiteInitiative        = 36, ///< Indicates that white has the initiative in this position.
    BlackInitiative        = 37  ///< Indicates that black has the initiative in this position.
};

/** Converts a NAG to its typographic representation, encoded in UTF8.
    @see NAG
    @ingroup notation
 */
[[nodiscard]] auto format_nag(NAG nag) -> std::string_view;

/** A record of a complete game, including some metadata.
    This structure is returned by the ``from_pgn()`` method.

    @see GameRecord::Pointer
    @ingroup notation
 */
struct [[nodiscard]] GameRecord final {
    /** This game's metadata. The keys will be things like
        "Event", "Site", "Date", etc. The values will not include
        surrounding quotes.
     */
    std::unordered_map<string, string> metadata;

    /** If the game ended in a conclusive result, this holds the
        appropriate Result enumeration. If the game is ongoing,
        this is ``nullopt``.

        Note that this may be different from ``record.get_final_position().get_result()``,
        as that function only accounts for decisive board state. This value
        may be set if a player resigned or the game was adjudicated.
     */
    std::optional<game::Result> result;

    struct Move;

    /** This struct represents a variation, or a line of moves. */
    struct Variation final {
        /** The moves in this variation. */
        std::vector<Move> moves;

        /** The starting position of this variation. */
        Position startingPosition;

        /** Each variation in a game is assigned a unique ID. */
        size_t variationID { 0uz };
    };

    /** Records a game move alongside an optional comment, NAG annotations, and possible variations. */
    struct Move final {
        /** The move. */
        moves::Move move;

        /** The comment string associated with this move.
            Empty if this move has no comment.
         */
        string comment;

        /** If this move was annotated with one or more Numerical
            Annotation Glyph, this contains the numerical codes that
            followed each ``$`` character in the original PGN.

            For example, for a move annotated ``!``, this would be 1,
            for a ``?`` this would be 2, etc.
         */
        std::vector<NAG> nags;

        /** If this move has alternate possible continuations, they are
            stored here. The first move in each of these variations is
            the move that could've been played instead of ``move``.
         */
        std::vector<Variation> variations;
    };

    /** This game's moves. */
    Variation moves;

    /** Returns the starting position of this game. */
    [[nodiscard]] auto get_starting_position() const -> Position { return moves.startingPosition; }

    /** Returns the final position of this game. */
    [[nodiscard]] auto get_final_position() const -> Position;

    /** Returns an empty game with the given starting position. */
    [[nodiscard]] static auto from_starting_position(const Position& pos) -> GameRecord
    {
        GameRecord game;

        game.moves.startingPosition = pos;

        return game;
    }

    class Pointer;
};

/** A lightweight cursor to one point in a GameRecord's move tree.

    A Pointer refers either to the game's starting position, or to the point just after
    a given move, in the main line or in any (possibly nested) variation. Pointers are
    immutable values: the navigation functions return a new Pointer (or ``nullopt`` if
    the requested step isn't possible), leaving the original unchanged.

    A Pointer doesn't store a reference to its GameRecord; it only stores a path of indices
    from the root of the move tree, so it stays valid if the GameRecord is copied or moved,
    & is cheap to copy & compare. Functions that need to look at the game take it as a
    parameter; it's up to the caller to always pass the same game.

    The path is a list of Branch objects, one for each variation that was entered, starting
    from the main line, followed by the number of moves that have been played in the
    innermost line. Each point in the move tree has exactly one representation: a Pointer
    inside a variation is always after at least one of that variation's moves, because the
    point before a variation's first move is the same as the point in the parent line just
    before the move that the variation is an alternative to.

    Invalidation rules: a Pointer refers to its node by index, so:
    - Appending moves to the end of any line, adding variations after a move's existing
      ones, or editing a move's comment or NAGs never invalidates a Pointer.
    - Inserting or removing moves or variations invalidates any Pointer whose path passes
      through or after the modified index in the same line; such a Pointer may then refer
      to a different node, or to none (see is_valid()).
    - Changing a move or the starting position doesn't invalidate a Pointer's path, but
      the positions computed for it will reflect the change (& may be illegal if later
      moves no longer make sense).
    - Assigning a different game (e.g. loading a new PGN) invalidates all Pointers;
      reset them to start().

    Unless otherwise noted, functions that take a GameRecord require that the Pointer is
    valid for that game (see is_valid()), & throw ``std::out_of_range`` if it isn't.

    @see GameRecord
    @ingroup notation
 */
class [[nodiscard]] GameRecord::Pointer final {
public:
    /** Describes entering a variation from its parent line. */
    struct Branch final {
        /** The index, in the parent line, of the move that the variation is an alternative to. */
        size_t moveIndex { 0uz };

        /** The index of the variation in that move's list of variations. */
        size_t variationIndex { 0uz };

        /** Branches are equal if they enter the same variation. */
        [[nodiscard]] constexpr auto operator==(const Branch&) const noexcept -> bool = default;
    };

    /** Returns a Pointer to the starting position of any game.
        A default-constructed Pointer is also at the start.
     */
    [[nodiscard]] static auto start() noexcept -> Pointer { return { }; }

    /** Returns a Pointer to the end of the given game's main line.
        If the game has no moves, this is the same as start().
     */
    [[nodiscard]] static auto main_line_end(const GameRecord& game) -> Pointer;

    /** Pointers are equal if they refer to the same point in the move tree. */
    [[nodiscard]] auto operator==(const Pointer&) const noexcept -> bool = default;

    /// @name Querying the pointer
    /// @{

    /** Returns true if this Pointer refers to the starting position of the game. */
    [[nodiscard]] auto is_start() const noexcept -> bool { return path.empty() and plyInLine == 0uz; }

    /** Returns true if this Pointer is in the game's main line, false if it's in a variation. */
    [[nodiscard]] auto is_main_line() const noexcept -> bool { return path.empty(); }

    /** Returns how deeply nested this Pointer's line is.
        This is 0 for the main line, 1 for a variation of the main line, etc.
     */
    [[nodiscard]] auto get_variation_depth() const noexcept -> size_t { return path.size(); }

    /** Returns the variations that were entered to reach this Pointer's line, starting from the main line. */
    [[nodiscard]] auto get_path() const noexcept -> std::span<const Branch> { return path; }

    /** Returns the number of moves played in this Pointer's line to reach this point.
        This is never 0 inside a variation.
     */
    [[nodiscard]] auto get_ply_in_line() const noexcept -> size_t { return plyInLine; }

    /** Returns the number of half-moves played from the game's starting position to reach this point. */
    [[nodiscard]] auto get_ply() const noexcept -> size_t;

    /** Returns true if this Pointer's path refers to a point that exists in the given game.
        This function never throws.
     */
    [[nodiscard]] auto is_valid(const GameRecord& game) const noexcept -> bool;

    /// @}

    /// @name Accessing the game
    /// @{

    /** Returns the line (the main line, or a variation) that this Pointer is in. */
    [[nodiscard]] auto get_line(const GameRecord& game) const -> const Variation&;

    /** Returns the move that led to this point, including its comment & NAGs.
        Returns nullptr if this Pointer is at the start of the game.
     */
    [[nodiscard]] auto get_move(const GameRecord& game) const -> const Move*;

    /** Returns the next move in this Pointer's line (the move that next() would play).
        Returns nullptr if this Pointer is at the end of its line.
     */
    [[nodiscard]] auto get_next_move(const GameRecord& game) const -> const Move*;

    /** Returns the variations that branch at the next move, i.e. the alternatives to
        get_next_move(). Returns an empty span if this Pointer is at the end of its line.

        @see enter_variation()
     */
    [[nodiscard]] auto get_variations(const GameRecord& game) const -> std::span<const Variation>;

    /** Returns the position at this point, computed by playing the moves along this
        Pointer's path from the game's starting position.
     */
    [[nodiscard]] auto get_position(const GameRecord& game) const -> Position;

    /** Returns all the moves played to reach this point from the game's starting position, in order. */
    [[nodiscard]] auto get_moves(const GameRecord& game) const -> std::vector<moves::Move>;

    /** Returns the full move number of the move that led to this point, as it would be
        written in PGN (e.g. 3 for both ``3.Bb5`` & ``3...a6``). If this Pointer is at
        the start of the game, returns the starting position's full move number.
     */
    [[nodiscard]] auto get_move_number(const GameRecord& game) const -> size_t;

    /// @}

    /// @name Navigation
    /// @{

    /** Returns a Pointer to the point after the next move in this line.
        Returns nullopt if this Pointer is at the end of its line.
     */
    [[nodiscard]] auto next(const GameRecord& game) const -> std::optional<Pointer>;

    /** Returns a Pointer to the point before the move that led here. From the first move
        of a variation, this returns to the parent line, just before the move that the
        variation is an alternative to. Returns nullopt if this Pointer is at the start
        of the game.
     */
    [[nodiscard]] auto previous() const -> std::optional<Pointer>;

    /** Returns a Pointer to the start of this Pointer's line. For the main line, this is
        the starting position of the game; for a variation, this is just after the
        variation's first move.
     */
    [[nodiscard]] auto line_start() const -> Pointer;

    /** Returns a Pointer to the end of this Pointer's line. */
    [[nodiscard]] auto line_end(const GameRecord& game) const -> Pointer;

    /** Returns a Pointer to the point just after the first move of the given variation
        of the next move. Returns nullopt if this Pointer is at the end of its line, if
        there's no variation with that index, or if that variation has no moves.

        @see get_variations()
     */
    [[nodiscard]] auto enter_variation(
        const GameRecord& game, size_t variationIndex) const
        -> std::optional<Pointer>;

    /** Returns a Pointer to the point just after the first move of the given variation
        of the move that led to this point, i.e. an alternative to get_move(). Returns
        nullopt if this Pointer is at the start of the game, if there's no variation with
        that index, or if that variation has no moves.

        This is the only way to reach a variation of the first move of another variation,
        because the point before a variation's first move is in the parent line (see
        enter_variation()).
     */
    [[nodiscard]] auto enter_move_variation(
        const GameRecord& game, size_t variationIndex) const
        -> std::optional<Pointer>;

    /** Returns a Pointer to the parent line, at the point where this Pointer's variation
        branches off, i.e. just before the move that the variation is an alternative to.
        If that move is the first move of another variation, this continues out to the
        point where that variation branches off, & so on.
        Returns nullopt if this Pointer is in the main line.
     */
    [[nodiscard]] auto exit_variation() const -> std::optional<Pointer>;

    /// @}

private:
    std::vector<Branch> path;

    size_t plyInLine { 0uz };
};

/** Parses the text of a PGN @cite Edwards_1994 file into a GameRecord object.

    If the input string cannot be parsed correctly, returns an explanatory error string.

    @ingroup notation
    @relates GameRecord
    @see parse_all_pgns()
 */
[[nodiscard]] auto from_pgn(
    std::string_view pgnText)
    -> std::expected<GameRecord, std::string>;

/** Parses a text file that may contain 0 or more PGNs into a list of
    GameRecord objects. PGNs in the ``fileContent`` should be separated
    by at least 1 newline character. If parsing any of the PGNs fails,
    they will simply be omitted from the list, and any exceptions raised
    by parsing will not be propagated.

    @ingroup notation
    @relates GameRecord
    @see from_pgn()
 */
[[nodiscard]] auto parse_all_pgns(
    std::string_view fileContent)
    -> std::vector<GameRecord>;

/** Creates a PGN @cite Edwards_1994 string from the given game record.

    @param game The game record to serialize.

    @param useBlockComments If true (the default), move comment strings will
    be written using the ``{<comment>}`` syntax. If false, comments will be
    written using ``; <comment>\n``.

    @ingroup notation
    @relates GameRecord
 */
[[nodiscard]] auto to_pgn(
    const GameRecord& game, bool useBlockComments = true)
    -> string;

} // namespace chess::notation
