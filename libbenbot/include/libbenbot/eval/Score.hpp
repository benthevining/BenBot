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
    This file defines the Score struct.
    @ingroup eval
 */

#pragma once

#include <cassert>
#include <cmath>   // IWYU pragma: keep - for std::abs()
#include <cstddef> // IWYU pragma: keep - for size_t
#include <cstdint> // IWYU pragma: keep - for std::int16_t
#include <format>
#include <libchess/uci/Printing.hpp>
#include <limits>
#include <utility>

namespace ben_bot::eval {

using std::size_t;

/** Signed integer type used to represent evaluation values.
    @ingroup eval
 */
using Value = std::int16_t;

/** Arbitrary value used as the starting beta value for alpha/beta search.
    This should be larger than mate, but smaller than the data type's max
    (to avoid issues with sign flipping).

    @ingroup eval
 */
inline constexpr Value MAX { std::numeric_limits<Value>::max() - UINT16_C(5) };

/** The maximum possible evaluation score, i.e., if the side to move
    has mate-in-1. If the side to move is in checkmate, the evaluation
    is ``-MATE``.

    @ingroup eval
 */
inline constexpr Value MATE { MAX / UINT16_C(2) };

/** A neutral, or draw, score.
    @ingroup eval
 */
inline constexpr Value DRAW { UINT16_C(0) };

/** The most plies from the root that a tablebase win can be found at.
    This must be at least the search's maximum ply, ``search::MAX_PLY``.

    @ingroup eval
 */
inline constexpr Value MAX_TB_PLY { 255 };

/** The score for a position that the endgame tablebases say is won for the
    side to move. Tablebase wins found further from the root score lower,
    down to ``TB_WIN_IN_MAX_PLY``. These scores are all below ``MATE``, so a
    tablebase win is never mistaken for a forced mate, & a forced mate always
    scores higher than a tablebase win.

    @ingroup eval
 */
inline constexpr Value TB_WIN { MATE - 1 - MAX_TB_PLY };

/** The lowest score that a tablebase win can have.
    Static evaluations are always kept below this, so that they can't be
    mistaken for tablebase wins.

    @ingroup eval
 */
inline constexpr Value TB_WIN_IN_MAX_PLY { TB_WIN - MAX_TB_PLY };

/** An evaluation score.
    This is essentially a wrapper around an integer value, with a few helper
    methods.

    @ingroup eval
 */
struct Score final {
    /** The evaluation value, in centipawns. */
    Value value { UINT16_C(0) };

    /** Implicitly converts this score object to its integer value.
        This method is intentionally not explicit, which allows score
        objects to be transparently compared as integers.
     */
    constexpr operator Value() const noexcept { return value; }

    /** Inverts the score. */
    [[nodiscard]] constexpr auto operator-() const noexcept -> Score { return { static_cast<Value>(-value) }; }

    /// @name Mate queries
    /// @{

    /** Returns true if this score represents checkmate (either winning or losing). */
    [[nodiscard]] auto is_mate() const noexcept -> bool { return std::cmp_greater_equal(std::abs(value), MATE); }

    /** Returns true if this score is a winning mate score. */
    [[nodiscard]] constexpr auto is_winning_mate() const noexcept -> bool { return std::cmp_greater_equal(value, MATE); }

    /** Returns true if this score is a losing mate score. */
    [[nodiscard]] constexpr auto is_losing_mate() const noexcept -> bool { return std::cmp_less_equal(value, -MATE); }

    /** For a checkmate score, returns the number of plies from the root of the search
        tree to the checkmate position. This method asserts if the score is not mate.
     */
    [[nodiscard]] auto ply_to_mate() const noexcept -> size_t
    {
        assert(is_mate());

        return static_cast<size_t>(MAX - std::abs(value));
    }

    /// @}

    /// @name Tablebase & decisive queries
    /// @{

    /** Returns true if this score is a tablebase win (but not a forced mate). */
    [[nodiscard]] constexpr auto is_tb_win() const noexcept -> bool
    {
        return std::cmp_greater_equal(value, TB_WIN_IN_MAX_PLY) and std::cmp_less(value, MATE);
    }

    /** Returns true if this score is a tablebase loss (but not a forced mate). */
    [[nodiscard]] constexpr auto is_tb_loss() const noexcept -> bool
    {
        return std::cmp_less_equal(value, -TB_WIN_IN_MAX_PLY) and std::cmp_greater(value, -MATE);
    }

    /** Returns true if this score is a forced mate or a tablebase result, for either side.
        Search heuristics that assume a score is roughly a material balance shouldn't be
        applied to these scores.
     */
    [[nodiscard]] constexpr auto is_decisive() const noexcept -> bool
    {
        return is_decisive_win() or is_decisive_loss();
    }

    /** Returns true if this score is a forced mate or a tablebase win for the side to move. */
    [[nodiscard]] constexpr auto is_decisive_win() const noexcept -> bool
    {
        return std::cmp_greater_equal(value, TB_WIN_IN_MAX_PLY);
    }

    /** Returns true if this score is a forced mate or a tablebase loss for the side to move. */
    [[nodiscard]] constexpr auto is_decisive_loss() const noexcept -> bool
    {
        return std::cmp_less_equal(value, -TB_WIN_IN_MAX_PLY);
    }

    /// @}

    /** Returns a value suitable for storing in the transposition table.
        During search, mate & tablebase scores are based on ply from the root
        position; this function converts them to be relative to the node being
        stored (at ``plyFromRoot``), so that the distance is preserved when the
        entry is probed at a different ply.
     */
    [[nodiscard]] constexpr auto to_tt(size_t plyFromRoot) const noexcept -> Value;

    /** The libchess type used for printing UCI-formatted search information. */
    using LibchessScore = chess::uci::printing::SearchInfo::Score;

    /** Converts this score object to the libchess type used for printing UCI info. */
    [[nodiscard]] auto to_libchess() const noexcept -> LibchessScore;

    /** Returns a checkmate score.
        During search, mate scores are based on the distance from the root of the tree,
        so that the engine actually goes for mate.
     */
    [[nodiscard, gnu::const]] static constexpr auto mate(const size_t plyFromRoot) noexcept -> Score
    {
        // multiply by -1 here because this score is relative to the player who got mated
        return { static_cast<Value>(
            (MAX - static_cast<Value>(plyFromRoot)) * -1) };
    }

    /** Returns a tablebase win score, for a tablebase position found at ``plyFromRoot``.
        Like mate scores, these are based on the distance from the root, so that the
        engine heads for the closest tablebase win.
     */
    [[nodiscard, gnu::const]] static constexpr auto tb_win(const size_t plyFromRoot) noexcept -> Score
    {
        return { static_cast<Value>(TB_WIN - static_cast<Value>(plyFromRoot)) };
    }

    /** Returns a tablebase loss score, for a tablebase position found at ``plyFromRoot``. */
    [[nodiscard, gnu::const]] static constexpr auto tb_loss(const size_t plyFromRoot) noexcept -> Score
    {
        return -tb_win(plyFromRoot);
    }

    /** Converts a value from the transposition table to a score.
        This converts node-relative mate & tablebase scores back to ply-from-root scores.
     */
    [[nodiscard, gnu::const]] static constexpr auto from_tt(
        Value eval, size_t plyFromRoot) noexcept
        -> Score;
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

constexpr auto Score::to_tt(const size_t plyFromRoot) const noexcept -> Value
{
    const auto ply = static_cast<Value>(plyFromRoot);

    if (is_decisive_loss())
        return static_cast<Value>(value - ply);

    if (is_decisive_win())
        return static_cast<Value>(value + ply);

    return value;
}

constexpr auto Score::from_tt(
    const Value eval, const size_t plyFromRoot) noexcept
    -> Score
{
    const auto ply = static_cast<Value>(plyFromRoot);

    if (std::cmp_less_equal(eval, -TB_WIN_IN_MAX_PLY))
        return { static_cast<Value>(eval + ply) };

    if (std::cmp_greater_equal(eval, TB_WIN_IN_MAX_PLY))
        return { static_cast<Value>(eval - ply) };

    return { eval };
}

inline auto Score::to_libchess() const noexcept -> LibchessScore
{
    LibchessScore res;

    if (is_mate()) {
        auto ply = static_cast<int>(ply_to_mate());

        if (is_losing_mate())
            ply *= -1;

        res.value = LibchessScore::MateIn { .plies = ply };
    } else {
        res.value = LibchessScore::Centipawns { .value = value };
    }

    return res;
}

} // namespace ben_bot::eval

/** A specialization of ``std::formatter`` for Score objects.
    The formatter accepts no format arguments, and simply prints
    the score's integer value.

    @see ben_bot::eval::Score
    @ingroup eval
 */
template <>
struct std::formatter<ben_bot::eval::Score> final {
    template <typename ParseContext>
    // cppcheck-suppress functionStatic
    constexpr auto parse(ParseContext& ctx) -> typename ParseContext::iterator
    {
        return ctx.begin();
    }

    template <typename FormatContext>
    // cppcheck-suppress functionStatic
    auto format(
        const ben_bot::eval::Score& score, FormatContext& ctx) const
        -> typename FormatContext::iterator
    {
        return std::format_to(ctx.out(), "{}", score.value);
    }
};
