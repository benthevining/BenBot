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
#include <cstdint> // IWYU pragma: keep - for std::uint_least8_t
#include <format>
#include <functional>
#include <iostream>
#include <libbenbot/search/Callbacks.hpp>
#include <libbenbot/search/PrettyPrinting.hpp>
#include <libbenbot/search/Result.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/uci/Printing.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <termcolor/termcolor.hpp>
#include <utility>

namespace ben_bot::search {

auto Callbacks::make_uci_printer(
    std::function<bool()> isDebugMode)
    -> Callbacks
{
    namespace uci_printing = chess::uci::printing;

    auto printInfo = [isDebugMode](const Result& res) {
        const bool debug = isDebugMode();

        // in MultiPV mode, all lines are sent together
        for (auto lineIdx = 0uz; lineIdx < res.num_lines(); ++lineIdx)
            search_info(res.to_libchess(debug, lineIdx));
    };

    Callbacks callbacks;

    callbacks.onSearchComplete = [printInfo](const Result& res) {
        printInfo(res);
        uci_printing::best_move(res.best_move(), res.ponder_move());
    };

    callbacks.onIteration = printInfo;

    // only the first line was searched, so the other lines aren't printed
    callbacks.onWindowFail = [isDebugMode](const Result& res) {
        search_info(res.to_libchess(isDebugMode()));
    };

    callbacks.onRootMove = [isDebugMode](const Move move, const size_t idx) {
        if (isDebugMode()) {
            uci_printing::currmove_info(
                move,
                idx + 1uz); // convert 0-based -> 1-based index
        }
    };

    // only the main thread prints, so the CPU number is omitted
    callbacks.onCurrLine = [](const std::span<const Move> line) {
        uci_printing::currline_info(line);
    };

    callbacks.onRefutation = [](const Move move, const std::span<const Move> line) {
        uci_printing::refutation_info(move, line);
    };

    return callbacks;
}

namespace {
    using std::string;
    using std::string_view;

    void print_column_text(
        const string_view text)
    {
        static constexpr auto ColumnWidth = 13uz;

        assert(text.size() < ColumnWidth);

        std::cout << std::format(
            "{:^{}}",
            text.substr(0uz, ColumnWidth),
            ColumnWidth);
    }

    using Score = chess::uci::printing::SearchInfo::Score;

    void print_score(
        const Score& score)
    {
        switch (score.get_type()) {
            using enum Score::Type;

            case Winning:
                std::cout << termcolor::green;
                break;
            case Losing:
                std::cout << termcolor::red;
                break;
            default: [[fallthrough]];
            case Equal:
                std::cout << termcolor::grey;
                break;
        }

        print_column_text(
            pretty_print::evaluation(score));

        std::cout << termcolor::reset;
    }

    using chess::game::Position;

    using MovePrinter = std::function<std::string(Move, const Position&)>;

    [[nodiscard]] auto format_pv(
        Position                    pos,
        const std::span<const Move> pv,
        const MovePrinter&          printMove) -> string
    {
        string result;

        for (const auto move : pv) {
            result.append(std::format("{} ", printMove(move, pos)));
            pos.make_move(move);
        }

        return result;
    }

    void print_table_header()
    {
        const auto outputLock = chess::uci::printing::lock_output();

        std::cout << termcolor::bold;

        print_column_text("Depth");
        print_column_text("Time");
        print_column_text("Nodes");
        print_column_text("NPS");
        print_column_text("Hashfull");
        print_column_text("TT hits");
        print_column_text("Beta cutoffs");
        print_column_text("MDP cutoffs");
        print_column_text("Static evals");
        print_column_text("Score");

        std::cout << "PV\n"
                  << termcolor::reset;
    }

    void pretty_print(
        const Result& res, const MovePrinter& printMove)
    {
        const auto outputLock = chess::uci::printing::lock_output();

        // depth
        print_column_text(
            std::format("{}/{}", res.depth, res.qDepth));

        // time
        print_column_text(
            pretty_print::duration(res.duration));

        // nodes
        print_column_text(
            pretty_print::nodes(res.nodesSearched));

        const auto libchess = res.to_libchess(false);

        // nodes per second
        print_column_text(
            pretty_print::nps(libchess.get_nps()));

        // hashfull
        print_column_text(
            pretty_print::hashfull(res.hashfull));

        // TT hits
        print_column_text(
            pretty_print::search_stat(
                res.transpositionTableHits, res.nodesSearched));

        // beta cutoffs
        print_column_text(
            pretty_print::search_stat(
                res.betaCutoffs, res.nodesSearched));

        // MDP cutoffs
        print_column_text(
            pretty_print::search_stat(
                res.mdpCutoffs, res.nodesSearched));

        // static evals
        print_column_text(
            pretty_print::search_stat(
                res.staticEvals, res.nodesSearched));

        // score
        print_score(libchess.score);

        // PV
        // NB. passing PV to operator<< by value gives a warning on MSVC
        const auto pv = format_pv(
            res.position, res.pv, printMove);
        std::cout << pv << '\n';

        // in MultiPV mode, print the other lines below, with only the score & PV columns filled in
        for (auto lineIdx = 1uz; lineIdx < res.num_lines(); ++lineIdx) {
            static constexpr auto NumEmptyColumns = 9uz;

            for (auto col = 0uz; col < NumEmptyColumns; ++col)
                print_column_text({ });

            print_score(res.to_libchess(false, lineIdx).score);

            const auto linePV = format_pv(
                res.position, res.otherLines.at(lineIdx - 1uz).pv, printMove);
            std::cout << linePV << '\n';
        }
    }
} // namespace

auto Callbacks::make_pretty_printer(
    MovePrinter&& printMove)
    -> Callbacks
{
    auto printIteration = [formatMove = std::move(printMove)](const Result& res) {
        pretty_print(res, formatMove);
    };

    Callbacks callbacks;

    callbacks.onSearchStart = []([[maybe_unused]] const Options& options) {
        print_table_header();
    };

    callbacks.onSearchComplete = printIteration;
    callbacks.onIteration      = std::move(printIteration);

    return callbacks;
}

} // namespace ben_bot::search
