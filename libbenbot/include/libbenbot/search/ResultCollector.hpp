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
    This file defines the search result collector.
    @ingroup search
 */

#pragma once

#include <cstddef> // IWYU pragma: keep - for size_t
#include <functional>
#include <libbenbot/search/Callbacks.hpp>
#include <libbenbot/search/Result.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <optional>
#include <vector>

namespace ben_bot::search {

struct Context;
struct Options;

using chess::game::Position;
using chess::moves::Move;
using std::size_t;

/** This struct collects everything that a search reports through its callbacks,
    instead of printing it.

    To run a search on the calling thread & get its results back, use ``search()``:

    @code{.cpp}
    search::Options options;
    options.depth = 5uz;

    const auto results = search::ResultCollector::search(position, options);
    @endcode

    To collect the results of a search that runs on another thread, give the callbacks
    returned by ``make_callbacks()`` to a Context or Thread.

    @ingroup search
    @see Callbacks
 */
struct [[nodiscard]] ResultCollector final {
    /** Function type that accepts a single Result argument. */
    using ResultCallback = std::function<void(const Result&)>;

    /** Creates a result collector.

        @param onResultToUse If not null, this function object will be invoked with each result
        as it's collected (each iteration's result & the final result), for example to print
        progress output. It's invoked on the thread that's searching.
     */
    explicit ResultCollector(ResultCallback&& onResultToUse = nullptr);

    /** A refutation of a root move reported by the search. */
    struct Refutation final {
        /** The root move that is refuted. */
        Move move;

        /** The line that refutes the move. This may be empty if no refutation is known. */
        std::vector<Move> line;

        /** The index of the result that this refutation was reported with. Each iteration's
            refutations are reported before that iteration's result, so this is an index into
            ``iterations``, or ``iterations.size()`` if the refutation was reported with the
            final result.

            @see get_result()
         */
        size_t resultIndex { 0uz };
    };

    /** The results of each iteration of the iterative deepening loop, in the order they were
        reported. The last iteration of a search to a fixed depth is only reported as the
        ``finalResult``.
     */
    std::vector<Result> iterations;

    /** The result of the completed search. This is ``nullopt`` until the search completes. */
    std::optional<Result> finalResult;

    /** Each root move that was searched, in the order they were searched, over all iterations. */
    std::vector<Move> rootMoves;

    /** Each line that the search reported it was calculating. These are only reported when the
        ``Options::showCurrLine`` flag is set.
     */
    std::vector<std::vector<Move>> currLines;

    /** Each refutation that the search reported. These are only reported when the
        ``Options::showRefutations`` flag is set.
     */
    std::vector<Refutation> refutations;

    /** Each result that the search reported when the first line's aspiration window failed.
        Each one's score is a bound.

        @see Callbacks::onWindowFail
     */
    std::vector<Result> windowFails;

    /** Returns the most recently collected result: the final result if the search has completed,
        otherwise the last iteration's result. Returns null if no results have been collected.
     */
    [[nodiscard]] auto latest_result() const noexcept -> const Result*;

    /** Returns the result that the given refutation was reported with. */
    [[nodiscard]] auto get_result(const Refutation& refutation) const -> const Result&;

    /** Clears all the collected results. */
    void clear();

    /** Creates a set of callbacks that record everything the search reports into this object.
        The collected results are cleared when a search using these callbacks starts.

        This object must outlive any Context that uses the returned callbacks. The callbacks are
        invoked on the thread that's searching, & don't synchronize with other threads reading
        this object.
     */
    [[nodiscard]] auto make_callbacks() -> Callbacks;

    /** Runs a search of the given position with the given context, on the calling thread, &
        returns everything that it reported. This replaces the context's callbacks; once this
        returns, the context doesn't have any.
     */
    [[nodiscard]] static auto search(
        Context& context, const Position& position, const Options& options)
        -> ResultCollector;

    /** Runs a search of the given position with a new context, on the calling thread, &
        returns everything that it reported.
     */
    [[nodiscard]] static auto search(
        const Position& position, const Options& options)
        -> ResultCollector;

private:
    ResultCallback onResult;
};

} // namespace ben_bot::search
