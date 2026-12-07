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
#include <chrono>
#include <libbenbot/search/Options.hpp>
#include <libchess/uci/CommandParsing.hpp>

inline constexpr auto TAGS { "[search][time]" };

using ben_bot::search::Options;
using chess::uci::GoCommandOptions;
using std::chrono::milliseconds;

namespace {

inline constexpr milliseconds OVERHEAD { 50 };

} // namespace

TEST_CASE("Search options - movetime only", TAGS)
{
    GoCommandOptions go;
    go.searchTime = milliseconds { 1000 };

    const auto opts = Options::from_libchess(go, true, OVERHEAD);

    REQUIRE(opts.searchTime == milliseconds { 950 });
    REQUIRE_FALSE(opts.softSearchTime.has_value());
}

TEST_CASE("Search options - clock only", TAGS)
{
    GoCommandOptions go;
    go.whiteTimeLeft = milliseconds { 60'000 };
    go.blackTimeLeft = milliseconds { 60'000 };

    const auto opts = Options::from_libchess(go, true, OVERHEAD);

    REQUIRE(opts.searchTime.has_value());
    REQUIRE(opts.softSearchTime.has_value());
    REQUIRE(*opts.softSearchTime <= *opts.searchTime);
    REQUIRE(*opts.searchTime < milliseconds { 60'000 });
}

TEST_CASE("Search options - movetime with a clock caps the clock's limits", TAGS)
{
    // a bullet clock with a much longer movetime, as lichess-bot sends when its go_commands
    // set a movetime: the clock must not be ignored
    GoCommandOptions go;
    go.whiteTimeLeft = milliseconds { 10'000 };
    go.blackTimeLeft = milliseconds { 10'000 };
    go.searchTime    = milliseconds { 20'000 };

    GoCommandOptions clockOnly { go };
    clockOnly.searchTime.reset();

    const auto opts      = Options::from_libchess(go, true, OVERHEAD);
    const auto clockOpts = Options::from_libchess(clockOnly, true, OVERHEAD);

    REQUIRE(opts.searchTime == clockOpts.searchTime);
    REQUIRE(opts.softSearchTime == clockOpts.softSearchTime);
    REQUIRE(*opts.searchTime < milliseconds { 10'000 });

    // a short movetime caps both limits
    go.searchTime = milliseconds { 100 };

    const auto capped = Options::from_libchess(go, true, OVERHEAD);

    REQUIRE(capped.searchTime == milliseconds { 50 });
    REQUIRE(capped.softSearchTime == milliseconds { 50 });
}

TEST_CASE("Search options - infinite ignores the time limits", TAGS)
{
    GoCommandOptions go;
    go.infinite      = true;
    go.searchTime    = milliseconds { 1000 };
    go.whiteTimeLeft = milliseconds { 60'000 };

    const auto opts = Options::from_libchess(go, true, OVERHEAD);

    REQUIRE(opts.infinite);
    REQUIRE_FALSE(opts.searchTime.has_value());
    REQUIRE_FALSE(opts.softSearchTime.has_value());
}
