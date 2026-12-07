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
    This file defines some constants used throughout the search logic.
    @ingroup search
 */

#pragma once

namespace ben_bot::search {

/** The maximum depth that the search can reach.
    @ingroup search
 */
inline constexpr auto MAX_PLY = 255uz;

/** The deepest iteration that the iterative deepening loop will search.
    A deeper iteration couldn't search any further, since the search aborts when it reaches
    ``MAX_PLY``, and the transposition table can only store depths up to this - 1 (the depth
    that the root's children are searched with).
    @ingroup search
 */
inline constexpr auto MAX_DEPTH = MAX_PLY + 1uz;

/** The shallowest iteration that iterative deepening starts from, unless the depth limit is
    lower. The first iterations are very cheap, & seed the transposition table & the history
    tables for the deeper ones.
    @ingroup search
 */
inline constexpr auto MIN_ITERATION_DEPTH = 1uz;

/** The stack size of each thread that searches.
    The search recurses once per ply, up to ``MAX_PLY`` plies deep, & each ply uses about 3 KiB
    of stack in a Release build (more in Debug & sanitizer builds), so it can need more than
    the default stack size for a new thread, which is only 512 KiB on macOS. The memory is
    only reserved, so a generous size costs nothing until the search actually goes that deep.
    @ingroup search
 */
inline constexpr auto THREAD_STACK_SIZE = 64uz * 1024uz * 1024uz;

} // namespace ben_bot::search
