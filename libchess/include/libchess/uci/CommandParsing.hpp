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

/** @defgroup uci UCI
    Utilities for working with the Universal Chess Interface. @cite Meyer-Kahlen_2006

    @ingroup libchess
 */

/** @file
    This file provides utilities for parsing command-line UCI @cite Meyer-Kahlen_2006 commands.
    @ingroup uci
 */

#pragma once

#include <chrono>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <expected>
#include <libchess/moves/MoveGen.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace chess::game {
struct Position;
} // namespace chess::game

/** This namespace contains utilities for working with UCI. @cite Meyer-Kahlen_2006
    @ingroup uci
 */
namespace chess::uci {

using game::Position;
using std::chrono::milliseconds;
using std::optional;
using std::size_t;
using std::string_view;

/** Parses the options following a UCI @cite Meyer-Kahlen_2006 "position" command into a Position object.
    The ``options`` should not include the "position" token itself.

    If the input string cannot be parsed correctly, returns an explanatory error string.

    @param options The text after the "position" token.
    @param chess960 If true, the position is always a Chess960 position (see
    ``Position::chess960``), as when the ``UCI_Chess960`` option is on. Otherwise, it's only
    a Chess960 position if the FEN string needs it.

    @ingroup uci
 */
[[nodiscard]] auto parse_position_options(string_view options, bool chess960 = false)
    -> std::expected<Position, std::string>;

/** This struct encapsulates the options to a UCI @cite Meyer-Kahlen_2006 "register" command.

    @ingroup uci
    @see parse_register_options()
 */
struct RegisterNowOptions final {
    /** The customer's name. */
    std::string name;

    /** The customer's registration code. */
    std::string code;
};

/** A simple convenience typedef.
    @ingroup uci
 */
using RegisterOptions = optional<RegisterNowOptions>;

/** Parses the options following a UCI @cite Meyer-Kahlen_2006 "register" command.
    The ``options`` should not include the "register" token itself.
    If this returns ``nullopt``, then the user sent a ``register later`` command.

    @ingroup uci
 */
[[nodiscard]] auto parse_register_options(string_view options) -> RegisterOptions;

/** This struct encapsulates the options given to a UCI @cite Meyer-Kahlen_2006 "go" command.

    @ingroup uci
    @see parse_go_options()
 */
struct [[nodiscard]] GoCommandOptions final {
    /** The search should be restricted to only these moves.
        Empty if the "moves" suboption was not specified.
     */
    moves::MoveList moves;

    /** True if this "go" command is in ponder mode. */
    bool ponderMode { false };

    /** If true, search until the "stop" command. */
    bool infinite { false };

    /** Number of milliseconds that White has left. */
    optional<milliseconds> whiteTimeLeft;

    /** Number of milliseconds that Black has left. */
    optional<milliseconds> blackTimeLeft;

    /** Increment for White, in milliseconds. */
    optional<milliseconds> whiteInc;

    /** Increment for Black, in milliseconds. */
    optional<milliseconds> blackInc;

    /** Search for exactly this number of milliseconds. */
    optional<milliseconds> searchTime;

    /** Number of moves to the next time control. */
    optional<size_t> movesToGo;

    /** Restrict the search to this many plies only. */
    optional<size_t> depth;

    /** Search this many nodes only. */
    optional<size_t> nodes;

    /** Search for a mate in this many moves. */
    optional<size_t> mateIn;
};

/** Parses the options following a UCI @cite Meyer-Kahlen_2006 "go" command.
    The ``options`` should not include the "go" token itself.

    @ingroup uci
    @relates GoCommandOptions
 */
[[nodiscard]] auto parse_go_options(
    string_view options, const Position& currentPosition)
    -> GoCommandOptions;

} // namespace chess::uci
