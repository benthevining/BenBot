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

#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <format>
#include <iostream>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/UCI.hpp>
#include <libchess/uci/Printing.hpp>
#include <libutil/Chrono.hpp>
#include <libutil/Variant.hpp>
#include <mutex>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace chess::uci::printing {

// NB. With our println calls, we explicitly provide std::cout as the first parameter, because
// when the first parameter is omitted, the default overload writes to the FILE* stdout, but we
// want to use C++ iostreams for all our I/O so that our logging facility works correctly

using std::cout;
using std::println;
using std::string;
using std::string_view;

using MaybeMove = std::optional<Move>;
using MoveSpan  = std::span<const Move>;

namespace {
    [[nodiscard]] auto chess960_flag() -> std::atomic_bool&
    {
        static std::atomic_bool flag { false };

        return flag;
    }

    [[nodiscard]] auto uci_move(const Move move) -> string
    {
        return notation::to_uci(move, is_chess960());
    }
} // namespace

void set_chess960(const bool chess960) noexcept
{
    chess960_flag().store(chess960, std::memory_order_relaxed);
}

auto is_chess960() noexcept -> bool
{
    return chess960_flag().load(std::memory_order_relaxed);
}

auto lock_output() -> std::unique_lock<std::recursive_mutex>
{
    static std::recursive_mutex mutex;

    return std::unique_lock { mutex };
}

auto info_string(const string_view info) -> std::monostate
{
    const auto outputLock = lock_output();

    println(cout, "info string {}", info);

    cout.flush();

    return std::monostate { };
}

void best_move(
    const Move bestMove, const MaybeMove ponderMove)
{
    const auto ponderMoveString = ponderMove
                                      .transform([](const Move move) {
                                          return std::format(" ponder {}", uci_move(move));
                                      })
                                      .value_or(string { });

    const auto outputLock = lock_output();

    println(cout,
        "bestmove {}{}",
        uci_move(bestMove), ponderMoveString);

    cout.flush();
}

void currmove_info(
    const Move currentMove, const size_t moveNum)
{
    const auto outputLock = lock_output();

    println(cout,
        "info currmove {} currmovenumber {}",
        uci_move(currentMove), moveNum);

    cout.flush();
}

void refutation_info(
    const Move move, const MoveSpan refutation)
{
    std::string refLineString;

    for (const auto lineMove : refutation)
        refLineString.append(std::format(" {}", uci_move(lineMove)));

    const auto outputLock = lock_output();

    println(cout,
        "info refutation {}{}",
        uci_move(move), refLineString);

    cout.flush();
}

void currline_info(
    const MoveSpan              line,
    const std::optional<size_t> cpuNum)
{
    const auto cpuNumStr = cpuNum
                               .transform([](const size_t num) {
                                   return std::format(" {}", num);
                               })
                               .value_or(string { });

    std::string lineStr;

    for (const auto move : line)
        lineStr.append(std::format(" {}", uci_move(move)));

    const auto outputLock = lock_output();

    println(cout,
        "info currline{}{}",
        cpuNumStr, lineStr);

    cout.flush();
}

auto SearchInfo::Score::MateIn::moves() const noexcept -> int
{
    return [ply = plies]() mutable {
        if (std::cmp_greater(ply, 0))
            ++ply;

        return ply / 2;
    }();
}

auto SearchInfo::Score::get_type() const noexcept -> Type
{
    return std::visit(
        util::Visitor {
            [](const Centipawns centi) noexcept {
                if (centi.value == 0)
                    return Type::Equal;

                if (centi.value > 0)
                    return Type::Winning;

                return Type::Losing;
            },
            [](const MateIn mate) {
                if (mate.plies > 0)
                    return Type::Winning;

                return Type::Losing;
            } },
        value);
}

auto SearchInfo::get_nps() const noexcept -> size_t
{
    using FractionalSeconds = util::FractionalDuration<std::chrono::seconds, double>;

    const auto seconds = duration_cast<FractionalSeconds>(time).count();

    if (seconds <= 0.)
        return 0uz;

    const auto nps = static_cast<double>(nodes) / seconds;

    return static_cast<size_t>(std::round(nps));
}

namespace {
    using Score = SearchInfo::Score;

    // [cp <x>]|[mate <x>] [lowerbound|upperbound]
    [[nodiscard]] auto score_string(const Score& score) -> string
    {
        auto string = std::visit(
            util::Visitor {
                [](const Score::Centipawns centipawns) { return std::format("cp {}", centipawns.value); },
                [](const Score::MateIn mate) { return std::format("mate {}", mate.moves()); } },
            score.value);

        assert(not(score.lowerBound and score.upperBound));

        if (score.lowerBound)
            string.append(" lowerbound");
        else if (score.upperBound)
            string.append(" upperbound");

        return string;
    }

    // if not empty, begins with a space:
    // * ""
    // * " pv <move...>"
    [[nodiscard]] auto pv_string(const MoveSpan pv) -> string
    {
        if (pv.empty()) {
            // this is possible if we're checkmated
            return { };
        }

        string result { " pv" };

        for (const auto move : pv)
            result.append(std::format(" {}", uci_move(move)));

        return result;
    }

    // if not empty, begins with a space:
    // * ""
    // * " multipv <n>"
    [[nodiscard]] auto multipv_string(
        const std::optional<size_t> multiPV) -> string
    {
        return multiPV
            .transform([](const size_t lineNum) {
                return std::format(" multipv {}", lineNum);
            })
            .value_or(string { });
    }

    // if not empty, begins with a space:
    // * ""
    // * " string <text>"
    [[nodiscard]] auto get_extra_info_string(const string_view info) -> string
    {
        if (info.empty())
            return { };

        return std::format(" string {}", info);
    }
} // namespace

void search_info(const SearchInfo& info)
{
    const auto outputLock = lock_output();

    println(cout,
        "info depth {} seldepth {}{} score {} time {} hashfull {} nodes {} nps {} tbhits {}{}{}",
        info.depth, info.selDepth,
        multipv_string(info.multiPV),
        score_string(info.score),
        info.time.count(), info.hashfull, info.nodes,
        info.get_nps(),
        info.tbHits,
        pv_string(info.pv),
        get_extra_info_string(info.extraInformation));

    cout.flush();
}

} // namespace chess::uci::printing
