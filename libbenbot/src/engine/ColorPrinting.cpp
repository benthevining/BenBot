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

#include <algorithm>
#include <beman/inplace_vector/inplace_vector.hpp>
#include <iostream>
#include <libbenbot/Resources.hpp>
#include <libbenbot/engine/ColorPrinting.hpp>
#include <libbenbot/engine/Engine.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/uci/Printing.hpp>
#include <libutil/Strings.hpp>
#include <libutil/TextTable.hpp>
#include <ranges>
#include <string_view>
#include <termcolor/termcolor.hpp>

namespace ben_bot {

using std::cout;
using std::string_view;

namespace {
    template <size_t MaxLines>
    [[nodiscard, gnu::pure]] auto get_at_most_n_lines(const string_view input)
    {
        using Lines = beman::inplace_vector::inplace_vector<string_view, MaxLines>;

        return util::strings::lines_view(input)
             | std::views::take(MaxLines)
             | std::ranges::to<Lines>();
    }
} // namespace

void Engine::print_logo_and_version() const
{
    const auto outputLock = chess::uci::printing::lock_output();

    static constexpr auto NumLogoLines = 11uz;

    const auto logoLines = get_at_most_n_lines<NumLogoLines>(resources::get_ascii_logo());

    cout << termcolor::grey << logoLines.front() << '\n'
         << termcolor::blue;

    std::ranges::for_each(
        logoLines | std::views::drop(1) | std::views::take(NumLogoLines - 2uz),
        [](const string_view line) {
            cout << line << '\n';
        });

    cout << termcolor::grey << logoLines.back() << "\n\n"
         << termcolor::reset << termcolor::bold << get_name() << ", "
         << termcolor::reset << "by " << get_author() << '\n'
         << termcolor::reset;
}

void print_colored_table(
    const util::strings::TextTable& table)
{
    const auto outputLock = chess::uci::printing::lock_output();

    table.print(
        [](const string_view heading) {
            // we want the heading text to be underlined, but not the
            // whitespace that follows the text to complete the cell
            const auto trimmed = util::strings::trim(heading);

            cout << termcolor::bold << termcolor::underline
                 << trimmed
                 << termcolor::reset;

            const auto numSpaces = heading.length() - trimmed.length();

            for (auto i = 0uz; i < numSpaces; ++i)
                cout << ' ';
        },
        [](const string_view cell) {
            cout << cell;
        },
        [](const string_view outline) {
            cout << termcolor::white << outline << termcolor::reset;
        },
        [] { cout << '\n'; });

    cout << termcolor::reset;
}

void print_colored_board(
    const Position& pos, const bool utf8)
{
    const auto outputLock = chess::uci::printing::lock_output();

    const auto boardStr = utf8 ? print_utf8(pos) : print_ascii(pos);

    static constexpr auto BoardLines = 9uz;

    const auto lines = get_at_most_n_lines<BoardLines>(boardStr);

    std::ranges::for_each(
        lines | std::views::take(BoardLines - 1uz),
        [](const string_view line) {
            cout << line.substr(0uz, line.length() - 1uz)
                 << termcolor::white << line.back() << '\n'
                 << termcolor::reset;
        });

    cout << termcolor::white << lines.back() << '\n'
         << termcolor::reset;
}

void print_labeled_info(
    const string_view label, const string_view info)
{
    const auto outputLock = chess::uci::printing::lock_output();

    cout << termcolor::white << label << termcolor::reset << info << '\n';
}

} // namespace ben_bot
