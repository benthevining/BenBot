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

#include <cassert>
#include <libbenbot/search/Callbacks.hpp>
#include <libbenbot/search/Context.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/Result.hpp>
#include <libbenbot/search/ResultCollector.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <span>
#include <utility>

namespace ben_bot::search {

ResultCollector::ResultCollector(ResultCallback&& onResultToUse)
    : onResult { std::move(onResultToUse) }
{
}

auto ResultCollector::latest_result() const noexcept -> const Result*
{
    if (finalResult.has_value())
        return &(*finalResult);

    if (iterations.empty())
        return nullptr;

    return &iterations.back();
}

auto ResultCollector::get_result(const Refutation& refutation) const -> const Result&
{
    if (refutation.resultIndex < iterations.size())
        return iterations.at(refutation.resultIndex);

    assert(finalResult.has_value());

    return *finalResult;
}

void ResultCollector::clear()
{
    iterations.clear();
    finalResult.reset();
    rootMoves.clear();
    currLines.clear();
    refutations.clear();
    windowFails.clear();
}

auto ResultCollector::make_callbacks() -> Callbacks
{
    Callbacks callbacks;

    callbacks.onSearchStart = [this]([[maybe_unused]] const Options& options) {
        clear();
    };

    callbacks.onWindowFail = [this](const Result& result) {
        windowFails.emplace_back(result);
    };

    callbacks.onIteration = [this](const Result& result) {
        iterations.emplace_back(result);

        if (onResult != nullptr)
            onResult(result);
    };

    callbacks.onSearchComplete = [this](const Result& result) {
        finalResult = result;

        if (onResult != nullptr)
            onResult(result);
    };

    callbacks.onRootMove = [this](const Move move, [[maybe_unused]] const size_t idx) {
        rootMoves.emplace_back(move);
    };

    callbacks.onCurrLine = [this](const std::span<const Move> line) {
        currLines.emplace_back(line.begin(), line.end());
    };

    callbacks.onRefutation = [this](const Move move, const std::span<const Move> line) {
        refutations.emplace_back(
            Refutation {
                .move        = move,
                .line        = { line.begin(), line.end() },
                .resultIndex = iterations.size() });
    };

    return callbacks;
}

auto ResultCollector::search(
    Context& context, const Position& position, const Options& options)
    -> ResultCollector
{
    ResultCollector results;

    context.set_callbacks(results.make_callbacks());
    context.set_position(position);
    context.set_options(options);

    // the setters above abort any in-progress search, so clear that before searching
    context.reset_abort();

    context.search();

    // the callbacks point to this collector, so they mustn't outlive it
    context.set_callbacks({ });

    return results;
}

auto ResultCollector::search(
    const Position& position, const Options& options)
    -> ResultCollector
{
    Context context;

    return search(context, position, options);
}

} // namespace ben_bot::search
