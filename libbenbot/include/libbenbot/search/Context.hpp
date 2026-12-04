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
    This file defines the search context class.
    @ingroup search
 */

#pragma once

#include <atomic>
#include <libbenbot/data-structures/ContinuationHistory.hpp>
#include <libbenbot/data-structures/HistoryTable.hpp>
#include <libbenbot/data-structures/TranspositionTable.hpp>
#include <libbenbot/search/Callbacks.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/Worker.hpp>
#include <libchess/game/Position.hpp>
#include <libutil/Memory.hpp>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace ben_bot::search {

using chess::game::Position;

/** This struct encapsulates everything needed to perform a search.
    You can keep one of these alive between searches by simply updating
    the options and then calling ``search()`` again.

    @ingroup search
 */
struct Context final {
    /** Creates a search context with empty callbacks. */
    Context();

    /** Creates a search context with a specified set of result callbacks. */
    explicit Context(Callbacks&& callbacksToUse);

    Context(const Context&)            = delete;
    Context& operator=(const Context&) = delete;

    Context(Context&&)            = delete;
    Context& operator=(Context&&) = delete;

    ~Context();

    /** Performs a search.
        Results will be propagated via the ``callbacks`` that have been
        assigned.

        The search may execute for a potentially unbounded amount of time.
        The search can be interrupted by calling the ``abort()`` method while
        ``search()`` is executing.
     */
    void search();

    /** This function may be called while ``search()`` is executing to interrupt
        the search. If a search is in progress, calling this method will cause the
        search routine to return at the next available point. This method returns
        immediately; to wait for the search to complete, call ``wait()`` after
        calling this method.
     */
    void abort() noexcept { exitFlag.store(true, std::memory_order::release); }

    /** Clears any previous ``abort()`` request, so that the next call to ``search()``
        will run. This must be called before starting each search; ``search()`` itself
        doesn't reset the flag, so that an ``abort()`` call made after a search has been
        requested but before it has actually begun still takes effect.
     */
    void reset_abort() noexcept { exitFlag.store(false, std::memory_order::release); }

    /** Marks a search as in progress before it has begun, so that ``in_progress()`` & ``wait()``
        count a search that's been handed to another thread but hasn't started yet. Otherwise
        ``wait()`` could return before the search even starts. ``search()`` clears this when it
        returns.
     */
    void mark_search_requested() noexcept { activeFlag.store(true, std::memory_order::release); }

    /** Clears the transposition table & the pawn hash table.
        If a search is in progress, this method aborts it and blocks until it returns.
     */
    void clear_transposition_table();

    /** Clears the killer moves & the history heuristic tables.
        This should be called at the start of each new game, along with
        ``clear_transposition_table()``, so that what was learnt in one game
        doesn't affect the next one.
        If a search is in progress, this method aborts it and blocks until it returns.
     */
    void clear_history();

    /** Sets the number of threads that each search uses.
        The thread that calls ``search()`` is always one of them, & the rest are helper
        threads that search the same position & share what they find through the
        transposition table.
        If a search is in progress, this method aborts it and blocks until it returns.
     */
    void set_num_threads(size_t numThreads);

    /** Returns the number of threads that each search uses. */
    [[nodiscard]] auto get_num_threads() const noexcept -> size_t { return helpers.size() + 1uz; }

    /** Returns the history heuristic table. */
    [[nodiscard]] auto get_history_table() const noexcept -> const HistoryTable& { return *mainWorker->history; }

    /** Returns the continuation history table. */
    [[nodiscard]] auto get_continuation_history() const noexcept -> const ContinuationHistory& { return *mainWorker->continuationHistory; }

    /** Resizes the transposition table.
        If a search is in progress, this method aborts it and blocks until it returns.
     */
    void resize_transposition_table(const size_t sizeMB)
    {
        abort();
        wait();
        transTable.resize(sizeMB);
    }

    /** Loads the Syzygy tablebases in the given directories (see ``syzygy::init()``).
        If a search is in progress, this method aborts it and blocks until it returns,
        since loading tablebases while the search is probing them isn't safe.

        @returns The largest number of pieces that the loaded tablebases cover,
        or 0 if none were found.
     */
    auto load_tablebases(std::string_view path) -> size_t;

    /** Probes the transposition table for the given position. */
    [[nodiscard]] auto probe_transposition_table(const Position& pos) const
        -> std::optional<TTData>
    {
        return transTable.find(pos);
    }

    /** Returns true if a search is currently in progress. */
    [[nodiscard]] auto in_progress() const noexcept -> bool { return activeFlag.load(std::memory_order::acquire); }

    /** Blocks the calling thread until the search in progress is complete.
        Returns immediately if no search was in progress when this function was called.
     */
    void wait() const;

    /** Sets whether the next search will be in ponder mode.
        When in ponder mode, the search will not exit until ``abort()`` or
        ``ponder_hit()`` are called.
     */
    void set_pondering(const bool isPonderMode) noexcept { pondering.store(isPonderMode, std::memory_order::release); }

    /** When in a ponder mode search, this exits the search. A ponder mode search
        will not exit until this method or ``abort()`` are called.
     */
    void ponder_hit() noexcept { pondering.store(false, std::memory_order::release); }

    /** Sets the position to be searched by the next search.
        If a search is in progress, this function aborts it and blocks until it completes.
     */
    void set_position(const Position& pos)
    {
        abort();
        wait();
        position = pos;

        // clear this so that all legal moves will be searched by default
        options.movesToSearch.clear();
    }

    /** Sets the options to be used by the next search.
        If a search is in progress, this function aborts it and blocks until it completes.
     */
    void set_options(const Options& opts)
    {
        abort();
        wait();
        options = opts;
    }

    /** Sets the options to be used by the next search.
        If a search is in progress, this function aborts it and blocks until it completes.
     */
    void set_options(const chess::uci::GoCommandOptions& opts)
    {
        abort();
        wait();
        options = Options::from_libchess(opts, position.is_white_to_move());
    }

    /** Sets the result callbacks that will be used for the next search.
        If a search is in progress, this function aborts it and blocks until it completes.
     */
    void set_callbacks(Callbacks&& callbacksToUse)
    {
        abort();
        wait();
        callbacks = std::move(callbacksToUse);
    }

    /** Returns the current position. */
    [[nodiscard]] auto get_position() const noexcept -> const Position& { return position; }

    /** Returns the current search parameters. */
    [[nodiscard]] auto get_options() const noexcept -> const Options& { return options; }

private:
    Position position;

    Options options;

    Callbacks callbacks;

    TranspositionTable transTable;

    // the worker that searches on the thread that calls search(). It's on the heap, so that
    // this context doesn't take up too much space on the stack of whichever thread creates it
    std::unique_ptr<Worker> mainWorker { std::make_unique<Worker>() };

    // these flags are all on their own cache lines to prevent
    // false sharing between the searcher & main (input) threads
    alignas(util::memory::CacheLineSize) std::atomic_bool exitFlag { false };
    alignas(util::memory::CacheLineSize) std::atomic_bool activeFlag { false };
    alignas(util::memory::CacheLineSize) std::atomic_bool pondering { false };

    // the main thread sets this to stop the helper threads once its own search is done
    alignas(util::memory::CacheLineSize) std::atomic_bool helpersStop { false };

    struct Helper;

    void stop_helpers();

    [[nodiscard]] auto helper_nodes_searched() const noexcept -> size_t;

    // if the root is in the Syzygy tablebases, removes the moves that don't keep the best result
    // from options.movesToSearch, & turns off probing in the search if it isn't needed. Returns
    // the number of tablebase probes, for the tbhits. This isn't thread safe, so it must be called
    // before the helpers start
    [[nodiscard]] auto filter_root_moves_with_tablebases() -> size_t;

    // declared last, so that the helpers are destroyed before anything they use
    std::vector<std::unique_ptr<Helper>> helpers;
};

} // namespace ben_bot::search
