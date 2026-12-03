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
#include <string_view>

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
    (or ; on Windows). An empty path, or <empty>, unloads all tablebases.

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

} // namespace ben_bot::syzygy
