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

#include <cstddef> // IWYU pragma: keep - for size_t
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/notation/PGN.hpp>
#include <numeric>
#include <optional>
#include <span>
#include <vector>

namespace chess::notation {

using std::size_t;
using Pointer   = GameRecord::Pointer;
using Variation = GameRecord::Variation;

namespace {

    // calls func with each move played to reach the pointer's position, in order
    // throws std::out_of_range if the pointer isn't valid for the game
    template <typename Func>
    void for_each_move_to(
        const GameRecord& game, const Pointer& pointer, const Func& func)
    {
        const Variation* line { &game.moves };

        for (const auto& branch : pointer.get_path()) {
            for (auto idx { 0uz }; idx < branch.moveIndex; ++idx)
                func(line->moves.at(idx).move);

            line = &line->moves.at(branch.moveIndex).variations.at(branch.variationIndex);
        }

        for (auto idx { 0uz }; idx < pointer.get_ply_in_line(); ++idx)
            func(line->moves.at(idx).move);
    }

} // namespace

auto Pointer::main_line_end(const GameRecord& game) -> Pointer
{
    Pointer pointer;

    pointer.plyInLine = game.moves.moves.size();

    return pointer;
}

auto Pointer::get_ply() const noexcept -> size_t
{
    return std::accumulate(
        path.begin(), path.end(),
        plyInLine,
        [](const size_t ply, const Branch& branch) {
            return ply + branch.moveIndex;
        });
}

auto Pointer::is_valid(const GameRecord& game) const noexcept -> bool
{
    const Variation* line { &game.moves };

    for (const auto& branch : path) {
        if (branch.moveIndex >= line->moves.size())
            return false;

        const auto& variations = line->moves[branch.moveIndex].variations;

        if (branch.variationIndex >= variations.size())
            return false;

        line = &variations[branch.variationIndex];
    }

    // a pointer inside a variation must be after at least one of its moves
    if (not path.empty() and plyInLine == 0uz)
        return false;

    return plyInLine <= line->moves.size();
}

auto Pointer::get_line(const GameRecord& game) const -> const Variation&
{
    const Variation* line { &game.moves };

    for (const auto& branch : path)
        line = &line->moves.at(branch.moveIndex).variations.at(branch.variationIndex);

    return *line;
}

auto Pointer::get_move(const GameRecord& game) const -> const Move*
{
    const auto& line = get_line(game);

    if (plyInLine == 0uz)
        return nullptr;

    return &line.moves.at(plyInLine - 1uz);
}

auto Pointer::get_next_move(const GameRecord& game) const -> const Move*
{
    const auto& line = get_line(game);

    if (plyInLine >= line.moves.size())
        return nullptr;

    return &line.moves[plyInLine];
}

auto Pointer::get_variations(const GameRecord& game) const -> std::span<const Variation>
{
    if (const auto* nextMove = get_next_move(game))
        return nextMove->variations;

    return { };
}

auto Pointer::get_position(const GameRecord& game) const -> Position
{
    auto position = game.get_starting_position();

    for_each_move_to(game, *this, [&position](const moves::Move move) {
        position.make_move(move);
    });

    return position;
}

auto Pointer::get_moves(const GameRecord& game) const -> std::vector<moves::Move>
{
    std::vector<moves::Move> movesPlayed;

    movesPlayed.reserve(get_ply());

    for_each_move_to(game, *this, [&movesPlayed](const moves::Move move) {
        movesPlayed.emplace_back(move);
    });

    return movesPlayed;
}

auto Pointer::get_move_number(const GameRecord& game) const -> size_t
{
    const auto startPos = game.get_starting_position();

    const auto startMoveNumber = static_cast<size_t>(startPos.fullMoveCounter);

    const auto ply = get_ply();

    if (ply == 0uz)
        return startMoveNumber;

    // the number of half-moves from White's move of the starting move number to the move that led here
    const auto halfMoves = ply - 1uz + (startPos.is_black_to_move() ? 1uz : 0uz);

    return startMoveNumber + (halfMoves / 2uz);
}

auto Pointer::next(const GameRecord& game) const -> std::optional<Pointer>
{
    if (plyInLine >= get_line(game).moves.size())
        return std::nullopt;

    auto copy { *this };

    ++copy.plyInLine;

    return copy;
}

auto Pointer::previous() const -> std::optional<Pointer>
{
    if (is_start())
        return std::nullopt;

    // from the first move of a variation, go back to the branch point in the parent line
    if (not path.empty() and plyInLine == 1uz)
        return exit_variation();

    auto copy { *this };

    --copy.plyInLine;

    return copy;
}

auto Pointer::line_start() const -> Pointer
{
    auto copy { *this };

    copy.plyInLine = path.empty() ? 0uz : 1uz;

    return copy;
}

auto Pointer::line_end(const GameRecord& game) const -> Pointer
{
    auto copy { *this };

    copy.plyInLine = get_line(game).moves.size();

    return copy;
}

auto Pointer::enter_variation(
    const GameRecord& game, const size_t variationIndex) const
    -> std::optional<Pointer>
{
    const auto variations = get_variations(game);

    if (variationIndex >= variations.size())
        return std::nullopt;

    if (variations[variationIndex].moves.empty())
        return std::nullopt;

    auto copy { *this };

    copy.path.emplace_back(Branch {
        .moveIndex      = plyInLine,
        .variationIndex = variationIndex });

    copy.plyInLine = 1uz;

    return copy;
}

auto Pointer::enter_move_variation(
    const GameRecord& game, const size_t variationIndex) const
    -> std::optional<Pointer>
{
    const auto* move = get_move(game);

    if (move == nullptr)
        return std::nullopt;

    if (variationIndex >= move->variations.size())
        return std::nullopt;

    if (move->variations[variationIndex].moves.empty())
        return std::nullopt;

    auto copy { *this };

    copy.path.emplace_back(Branch {
        .moveIndex      = plyInLine - 1uz,
        .variationIndex = variationIndex });

    copy.plyInLine = 1uz;

    return copy;
}

auto Pointer::exit_variation() const -> std::optional<Pointer>
{
    if (path.empty())
        return std::nullopt;

    auto copy { *this };

    // if the variation branches off from the first move of another variation,
    // the point before that move is in that variation's parent line, and so on
    do {
        copy.plyInLine = copy.path.back().moveIndex;

        copy.path.pop_back();
    } while (not copy.path.empty() and copy.plyInLine == 0uz);

    return copy;
}

} // namespace chess::notation
