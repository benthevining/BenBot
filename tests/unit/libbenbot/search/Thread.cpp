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
#include <cstddef>
#include <libbenbot/search/Callbacks.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/Result.hpp>
#include <libbenbot/search/Thread.hpp>

inline constexpr auto TAGS { "[search][thread]" };

using ben_bot::search::Result;
using std::size_t;

TEST_CASE("Search thread - searching as soon as start() returns", TAGS)
{
    // set by the background thread, & only read here after wait() returns
    size_t completedDepth { 0uz };

    ben_bot::search::Thread thread {
        ben_bot::search::Callbacks {
            .onSearchStart    = { },
            .onSearchComplete = [&completedDepth](const Result& result) { completedDepth = result.depth; },
            .onIteration  = { },
            .onRootMove   = { },
            .onCurrLine   = { },
            .onRefutation = { } }
    };

    // an infinite search only returns once it's aborted, so the search can't have finished
    // by the time we check it below
    ben_bot::search::Options options;
    options.depth    = 2uz;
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
    // before finishing depth 2, but depth 1 is always completed
    REQUIRE(completedDepth >= 1uz);
}
