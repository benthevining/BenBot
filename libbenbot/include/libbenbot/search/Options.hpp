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

/** @defgroup search Search
    Functions for searching to find the best move.

    @ingroup libbenbot
 */

/** @file
    This file defines the search options struct.
    @ingroup search
 */

#pragma once

#include <chrono>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <libchess/moves/MoveGen.hpp>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace chess::uci {
struct GoCommandOptions;
} // namespace chess::uci

namespace chess::game {
struct Position;
} // namespace chess::game

/** This namespace contains functions related to searching the
    move tree for the principal variation.

    @ingroup search
 */
namespace ben_bot::search {

using std::size_t;

/** This struct encapsulates the parameters to the search algorithm.

    @ingroup search
    @see Context
 */
struct Options final {
    /** The maximum search depth (in plies). */
    size_t depth { std::numeric_limits<size_t>::max() };

    /** The maximum search time. The search is aborted once this much time has passed. */
    std::optional<std::chrono::milliseconds> searchTime;

    /** A softer time limit: once this much time has passed, we don't start
        another iteration, but the current one is allowed to finish (up to ``searchTime``).
     */
    std::optional<std::chrono::milliseconds> softSearchTime;

    /** Move overhead time subtracted from maximum search time. */
    std::chrono::milliseconds moveOverhead { 0uz };

    /** Search only this many nodes. Setting this value too low can
        really emphasize the effects of our move ordering algorithm.
     */
    size_t maxNodes { std::numeric_limits<size_t>::max() };

    /** Restrict the search to only these moves.
        If this is empty, all legal moves in the position will be searched.
     */
    chess::moves::MoveList movesToSearch;

    /** If true, the search should not exit until a ``stop`` or ``exit``
        command is received.
     */
    bool infinite { false };

    /** Search for mate in this many moves. */
    std::optional<size_t> mateIn;

    /** The number of principal variations to search for and report.
        If this is greater than 1, the search will find the N best lines.
     */
    size_t multiPV { 1uz };

    /** The Syzygy tablebases are only probed in positions with at most this
        many pieces (or fewer, if the loaded tablebases don't go that far).
     */
    size_t syzygyProbeLimit { 7uz };

    /** In positions with as many pieces as the largest loaded tablebases, the
        tablebases are only probed with more than this much depth left.
     */
    size_t syzygyProbeDepth { 1uz };

    /** If true, wins & losses that the 50-move rule would turn into draws are scored as draws. */
    bool syzygy50MoveRule { true };

    /** If true, the search reports the line it's currently calculating as it starts
        searching each root move: the root move, followed by the line that the
        transposition table expects after it.
     */
    bool showCurrLine { false };

    /** If true, the search reports each root move other than the best move after every
        completed iteration, followed by the line that refutes it, as found in the
        transposition table.
     */
    bool showRefutations { false };

    /** When the first line's aspiration window fails low or high after the search has been
        running for at least this long, the search reports the score as an upper or lower
        bound (see ``Callbacks::onWindowFail``). Short searches don't report these, since
        they'd only add noise.
     */
    std::chrono::milliseconds windowFailReportDelay { 3000 };

    /** Serializes these options to a string. */
    [[nodiscard]] auto to_string() const -> std::string;

    /** Deserializes options from a string. */
    [[nodiscard]] static auto from_string(
        std::string_view             text,
        const chess::game::Position& currentPosition) -> Options;

    /** Translates the raw UCI "go" command options into this struct's fields.
        The move overhead is subtracted from the time we have available. The position is the one
        being searched: its side to move picks the clock, & its move number how many moves we
        assume are left in the game, if the go command doesn't say.
     */
    [[nodiscard]] static auto from_libchess(
        const chess::uci::GoCommandOptions& goOptions,
        const chess::game::Position&        position,
        std::chrono::milliseconds           overhead = std::chrono::milliseconds { 0 }) -> Options;
};

} // namespace ben_bot::search
