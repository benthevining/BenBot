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
    This file provides some utility functions for printing UCI-style @cite Meyer-Kahlen_2006 output.
    @ingroup uci
 */

#pragma once

#include <chrono>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <cstdint>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

/** This namespace contains utility functions for printing UCI-style @cite Meyer-Kahlen_2006 output.
    @ingroup uci
 */
namespace chess::uci::printing {

using moves::Move;
using std::size_t;

/** Locks standard output for the calling thread, until the returned lock is destroyed.

    Every function that writes to standard output holds this lock while it writes,
    so that output from different threads (such as the search thread & the thread
    reading UCI commands) is never interleaved. The lock is recursive, so a function
    that holds it can call others that take it.

    @ingroup uci
 */
[[nodiscard]] auto lock_output() -> std::unique_lock<std::recursive_mutex>;

/** Sets whether moves are printed in Chess960 form.
    When this is on, castling moves are printed as the king capturing its own rook
    (such as ``e1h1``); otherwise they're printed as the king's move (such as ``e1g1``).
    This setting applies to every function in this namespace that prints moves, and is
    controlled by the engine's ``UCI_Chess960`` option. It's off by default.

    @ingroup uci
    @see is_chess960()
 */
void set_chess960(bool chess960) noexcept;

/** Returns true if moves are being printed in Chess960 form.

    @ingroup uci
    @see set_chess960()
 */
[[nodiscard]] auto is_chess960() noexcept -> bool;

/** Prints a UCI-formatted @cite Meyer-Kahlen_2006 information string to standard output.
    This function should be used for any informational or debug output that
    an engine wants to print.

    @note This function returns a ``std::monostate`` object so that it is suitable
    for passing to functions such as ``std::expected::transform_error``.

    @ingroup uci
 */
std::monostate info_string(std::string_view info);

/** Prints a UCI-formatted @cite Meyer-Kahlen_2006 best move string to standard output.
    Specifying a ponder move is optional.

    @ingroup uci
 */
void best_move(
    Move                bestMove,
    std::optional<Move> ponderMove);

/** Informs the GUI that the engine is currently searching the given move.

    @note For the first move, ``moveNum`` should be 1, not 0!

    @ingroup uci
 */
void currmove_info(
    Move currentMove, size_t moveNum);

/** Prints information that the ``move`` is refuted by the line ``refutation``.
    If no refutation is found for ``move``, ``refutation`` can be empty.

    @ingroup uci
 */
void refutation_info(
    Move                  move,
    std::span<const Move> refutation = { });

/** Prints information about the current line being searched.
    ``cpuNum`` may be omitted if the engine is using just one CPU.
    In the multithreaded case, ideally all threads should send this
    information together. ``cpuNum`` should be a 1-based index.
 */
void currline_info(
    std::span<const Move> line,
    std::optional<size_t> cpuNum = std::nullopt);

/** This POD struct encapsulates the various information that can be printed
    about a search.

    @ingroup uci
    @see search_info()
 */
struct SearchInfo final {
    /** Represents the engine's evaluation of the line it is currently searching. */
    struct Score {
        /** This type holds a value in internal units (centipawns). */
        struct Centipawns final {
            /** The score in centipawns, from the engine's point of view. */
            int value { 0 };
        };

        /** This struct represents a mate score. */
        struct MateIn final {
            /** The number of plies until mate.
                The value should be negative if the engine is getting mated.
             */
            int plies { 0 };

            /** Returns the number of full moves to mate.
                The value is negative if the engine is getting mated.
             */
            [[nodiscard]] auto moves() const noexcept -> int;
        };

        /** The evaluation value. */
        std::variant<Centipawns, MateIn> value;

        /** True if the score is just a lower bound (ie, a beta cutoff). */
        bool lowerBound { false };

        /** True if the score is just an upper bound (ie, an alpha cutoff). */
        bool upperBound { false };

        /** This enum describes the different types of evaluations. */
        enum class Type : std::uint_least8_t {
            Winning, ///< A winning evaluation.
            Losing,  ///< A losing evaluation.
            Equal    ///< A drawn evaluation.
        };

        /** Returns this score's type. */
        [[nodiscard]] auto get_type() const noexcept -> Type;
    };

    /** The engine's evaluation of the root position. */
    Score score;

    /** The search depth, in plies, associated with this information. */
    size_t depth { 0uz };

    /** Selective search depth, in plies. */
    size_t selDepth { 0uz };

    /** The elapsed search time. */
    std::chrono::milliseconds time;

    /** The total number of nodes searched. */
    size_t nodes { 0uz };

    /** In MultiPV mode, this integer should be the number of the line that this info is for.
        In non-MultiPV mode, this should be ``nullopt``.
     */
    std::optional<size_t> multiPV;

    /** The principal variation found. */
    moves::MoveList pv;

    /** The transposition table was filled X permille by this search so far. */
    size_t hashfull { 0uz };

    /** The number of positions found in the endgame tablebases. */
    size_t tbHits { 0uz };

    /** An optional additional information string that will be printed along
        with the rest of the search information.
     */
    std::string extraInformation;

    /** Returns the nodes-per-second for this search. */
    [[nodiscard]] auto get_nps() const noexcept -> size_t;
};

/** Prints a UCI-formatted @cite Meyer-Kahlen_2006 search info string to standard output.

    @ingroup uci
    @relates SearchInfo
 */
void search_info(const SearchInfo& info);

} // namespace chess::uci::printing
