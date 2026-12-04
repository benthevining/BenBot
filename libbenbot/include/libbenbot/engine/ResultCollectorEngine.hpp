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
    This file defines an engine class that collects search results instead of printing them.
    @ingroup libbenbot
 */

#pragma once

#include <libbenbot/engine/Engine.hpp>
#include <libbenbot/search/Callbacks.hpp>
#include <libbenbot/search/ResultCollector.hpp>

namespace ben_bot {

/** A BenBot engine that collects search results instead of printing them.
    This is useful for embedding the engine in another application, such as the GUI.

    @ingroup libbenbot
    @see CLIEngine
 */
class [[nodiscard]] ResultCollectorEngine final : public Engine {
public:
    ResultCollectorEngine() = default;

    ~ResultCollectorEngine() override
    {
        // the searcher thread belongs to the base class, so it outlives the collector
        // that its callbacks write to, unless the search is stopped first
        auto& engine = static_cast<uci::EngineBase&>(*this);

        engine.abort_search();
        engine.wait();
    }

    ResultCollectorEngine(const ResultCollectorEngine&)            = delete;
    ResultCollectorEngine& operator=(const ResultCollectorEngine&) = delete;

    ResultCollectorEngine(ResultCollectorEngine&&)            = delete;
    ResultCollectorEngine& operator=(ResultCollectorEngine&&) = delete;

    /** Returns everything that the last search reported.
        The searcher thread writes to this while a search is in progress.
     */
    [[nodiscard]] auto get_results() const noexcept -> const search::ResultCollector&
    {
        return results;
    }

private:
    [[nodiscard]] auto create_search_callbacks() -> search::Callbacks override
    {
        return results.make_callbacks();
    }

    search::ResultCollector results;
};

} // namespace ben_bot
