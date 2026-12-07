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

#include <catch2/catch_test_macros.hpp>
#include <libbenbot/search/Constants.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/ResultCollector.hpp>
#include <libbenbot/search/Thread.hpp>

inline constexpr auto TAGS { "[search][thread]" };

TEST_CASE("Search thread - searching as soon as start() returns", TAGS)
{
    // written to by the background thread, & only read here after wait() returns
    ben_bot::search::ResultCollector results;

    ben_bot::search::Thread thread { results.make_callbacks() };

    // an infinite search only returns once it's aborted, so the search can't have finished
    // by the time we check it below
    ben_bot::search::Options options;
    options.depth    = 4uz;
    options.infinite = true;

    thread.context.set_options(options);

    thread.start();

    // the background thread may not have picked the search up yet, but the context must
    // already count as searching, or wait() could return before the search has even begun
    REQUIRE(thread.context.in_progress());

    thread.context.abort();
    thread.context.wait();

    REQUIRE(not thread.context.in_progress());

    // the search complete callback runs before wait() returns. It may have been aborted
    // before finishing depth 4, but the first iteration is always completed
    REQUIRE(results.finalResult.has_value());
    REQUIRE(results.finalResult->depth >= ben_bot::search::MIN_ITERATION_DEPTH);
}
