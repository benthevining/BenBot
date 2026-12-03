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
    This file provides functions for loading & probing Syzygy endgame tablebases.
    @ingroup benbot_tablebases
 */

#pragma once

#include <cstddef> // IWYU pragma: keep - for size_t
#include <cstdint>
#include <libchess/moves/Move.hpp>
#include <optional>
#include <string_view>
#include <vector>

namespace chess::game {
struct Position;
} // namespace chess::game

/** This namespace contains functions for probing Syzygy endgame tablebases.
    The probing is done by the Fathom library. Its state is global to the
    process, so every search context shares the same loaded tablebases.

    @ingroup benbot_tablebases
 */
namespace ben_bot::syzygy {

/** @defgroup benbot_tablebases Endgame tablebases
    Syzygy endgame tablebase probing.
 */

/** Loads the tablebase files found in the given directories, replacing any
    that were already loaded. Multiple directories are separated by :
    (or ; on Windows). An empty path, or ``<empty>``, unloads all tablebases.

    This must not be called while any search is running.

    @returns The largest number of pieces that the loaded tablebases cover,
    or 0 if none were found.

    @ingroup benbot_tablebases
 */
auto init(std::string_view path) -> std::size_t;

/** Returns the largest number of pieces that the loaded tablebases cover,
    or 0 if none are loaded.

    @ingroup benbot_tablebases
 */
[[nodiscard]] auto largest() noexcept -> std::size_t;

/** The result of a WDL (win/draw/loss) probe, from the side to move's perspective.

    @ingroup benbot_tablebases
 */
enum class WDL : std::uint8_t {
    Loss,        ///< A loss.
    BlessedLoss, ///< A loss, but the 50-move rule saves the side to move.
    Draw,        ///< A draw.
    CursedWin,   ///< A win, but the 50-move rule turns it into a draw.
    Win          ///< A win.
};

/** Probes the WDL tablebases for the given position.

    This returns ``nullopt`` if the position has more pieces than the loaded
    tablebases cover, if either side can still castle, if the halfmove clock
    isn't 0, or if the probe fails for any other reason (for example, a
    missing table). This is thread safe, & is meant to be called during the search.

    @ingroup benbot_tablebases
 */
[[nodiscard]] auto probe_wdl(const chess::game::Position& position) -> std::optional<WDL>;

/** A root move, & how good the tablebases say it is.

    @ingroup benbot_tablebases
 */
struct RankedMove final {
    /** The move. */
    chess::moves::Move move;

    /** The tablebase rank of this move. Higher ranks are better: 1000 is a
        sure win, 0 is a draw, & negative ranks are losses. With DTZ tables,
        quicker wins & slower losses rank higher within those groups.
     */
    int rank { 0 };
};

/** The result of ranking the root moves with the tablebases.

    @ingroup benbot_tablebases
 */
struct RootRanking final {
    /** Every legal move in the position, sorted from the best rank to the worst. */
    std::vector<RankedMove> moves;

    /** True if the moves were ranked with the DTZ tables, false if only
        the WDL tables were available.
     */
    bool usedDTZ { false };
};

/** Ranks every legal move in the given position using the tablebases.

    This tries the DTZ tables first, then falls back to the WDL tables if
    some DTZ tables are missing. It returns ``nullopt`` in the same cases as
    probe_wdl() (except that the halfmove clock can be anything), or if the
    position has no legal moves.

    This is not thread safe: it should only be called once per search, at
    the root, before any helper threads start.

    @param position The position to rank the moves of.
    @param useRule50 If true, wins that the 50-move rule would turn into draws are ranked as draws.
    @param hasRepeated True if a position has repeated since the last capture or pawn move.

    @ingroup benbot_tablebases
 */
[[nodiscard]] auto rank_root_moves(
    const chess::game::Position& position,
    bool                         useRule50,
    bool                         hasRepeated = false)
    -> std::optional<RootRanking>;

} // namespace ben_bot::syzygy
