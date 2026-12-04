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
    This file defines the search callbacks struct.
    @ingroup search
 */

#pragma once

#include "libchess/game/Position.hpp"

#include <functional>
#include <libchess/moves/Move.hpp>
#include <span>
#include <string>

namespace chess::game {
struct Position;
} // namespace chess::game

namespace ben_bot::search {

struct Options;
struct Result;

using chess::moves::Move;

/** This struct encapsulates a set of functions that will be called to
    process search progress and results. Search results are always
    retrieved through these callbacks.

    Each function object may be null, in which case that information
    is ignored. Rather than filling in every member, use one of the
    factory functions below, or ``ResultCollector::make_callbacks()``,
    or assign only the members you need to a default-constructed object.
    When adding a new callback, give it a null default, & handle it in
    ``make_uci_printer()`` & ``ResultCollector::make_callbacks()``.

    @ingroup search
    @see Context, ResultCollector
 */
struct Callbacks final {
    /** Function type that accepts a single Result argument. */
    using Callback = std::function<void(const Result&)>;

    /** Function object that will be invoked when a new search is started. */
    std::function<void(const Options&)> onSearchStart;

    /** Function object that will be invoked with results from a completed search. */
    Callback onSearchComplete;

    /** Function object that will be invoked with results from each iteration of
        the iterative deepening loop.
     */
    Callback onIteration;

    /** Function object that will be invoked with each root move being searched.
        The second argument is the index of the current move in the list of moves
        being searched.
     */
    std::function<void(Move, size_t)> onRootMove;

    /** Function object that will be invoked with the line that the search is currently
        calculating, starting with the root move. This is only called when the
        ``Options::showCurrLine`` flag is set.
     */
    std::function<void(std::span<const Move>)> onCurrLine;

    /** Function object that will be invoked with a root move & the line that refutes it.
        The line may be empty if no refutation is known. This is only called when the
        ``Options::showRefutations`` flag is set.
     */
    std::function<void(Move, std::span<const Move>)> onRefutation;

    /** Function object that will be invoked when the first line's aspiration window fails
        low or high, once the search has been running for ``Options::windowFailReportDelay``.
        The result's ``bound`` says which way it failed, & its PV is empty after a fail low.
        Only the main thread reports these.
     */
    Callback onWindowFail;

    /** Can be safely called without checking if ``onSearchStart`` is null. */
    void search_start(const Options& options) const
    {
        if (onSearchStart != nullptr)
            onSearchStart(options);
    }

    /** Can be safely called without checking if ``onSearchComplete`` is null. */
    void search_complete(const Result& result) const
    {
        if (onSearchComplete != nullptr) {
            [[likely]];
            onSearchComplete(result);
        }
    }

    /** Can be safely called without checking if ``onIteration`` is null. */
    void iteration_complete(const Result& result) const
    {
        if (onIteration != nullptr) {
            [[likely]];
            onIteration(result);
        }
    }

    /** Can be safely called without checking if ``onRootMove`` is null. */
    void root_move(const Move move, const size_t idx) const
    {
        if (onRootMove != nullptr) {
            onRootMove(move, idx);
        }
    }

    /** Can be safely called without checking if ``onCurrLine`` is null. */
    void curr_line(const std::span<const Move> line) const
    {
        if (onCurrLine != nullptr)
            onCurrLine(line);
    }

    /** Can be safely called without checking if ``onRefutation`` is null. */
    void refutation(const Move move, const std::span<const Move> line) const
    {
        if (onRefutation != nullptr)
            onRefutation(move, line);
    }

    /** Can be safely called without checking if ``onWindowFail`` is null. */
    void window_fail(const Result& result) const
    {
        if (onWindowFail != nullptr)
            onWindowFail(result);
    }

    /** Creates a set of callbacks that print UCI-formatted information and bestmove
        output to standard output.

        @param isDebugMode Function object that should return true if debug information
        should be included in the information output.
     */
    [[nodiscard]] static auto make_uci_printer(
        std::function<bool()> isDebugMode)
        -> Callbacks;

    /** Creates a set of callbacks that print search information in a human-readable
        table-aligned format.

        @param printMove Function object that will be used to format Move objects to display
        the PV.

        @note The output produced by these callbacks does not conform to the UCI protocol!
     */
    [[nodiscard]] static auto make_pretty_printer(
        std::function<std::string(Move, const chess::game::Position&)>&& printMove)
        -> Callbacks;
};

} // namespace ben_bot::search
