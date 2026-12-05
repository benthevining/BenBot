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
#include <array>
#include <cassert>
#include <libbenbot/data-structures/ContinuationHistory.hpp>
#include <libbenbot/data-structures/HistoryTable.hpp>
#include <libbenbot/data-structures/TranspositionTable.hpp>
#include <libbenbot/eval/Material.hpp>
#include <libbenbot/eval/SEE.hpp>
#include <libbenbot/search/MoveOrderer.hpp>
#include <libchess/board/Bitboard.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/moves/Patterns.hpp>
#include <libchess/pieces/Colors.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <libutil/Sort.hpp>
#include <limits>
#include <span>
#include <utility>

namespace ben_bot::search {

namespace {

    namespace piece_values = eval::piece_values;

    using chess::board::Bitboard;
    using chess::pieces::Color;
    using PieceType = chess::pieces::Type;

    // the TT move's score, which is larger than any other move can get
    constexpr auto TT_MOVE_SCORE { std::numeric_limits<int>::max() };

    // the base score of each category. These are far enough apart that good captures
    // always go before every other category, & bad captures after it
    constexpr auto GOOD_CAPTURE_BASE { 100000 };
    constexpr auto BAD_CAPTURE_BASE { -GOOD_CAPTURE_BASE };
    constexpr auto KILLER_BASE { 10000 };

    // bonuses & penalties applied on top of the category's score
    constexpr auto PV_NODE_BONUS { 15000 };
    constexpr auto CUT_NODE_PENALTY { 15000 };
    constexpr auto PROMOTION_MULTIPLIER { 15 };
    constexpr auto CASTLING_BONUS { 30 };
    constexpr auto PAWN_CONTROLS_PENALTY { 350 };
    constexpr auto CHECK_BONUS { 1250 };

    constexpr auto VICTIM_MULTIPLIER { 16 };
    constexpr auto HISTORY_DIVISOR { 8 };

    [[nodiscard, gnu::pure]] auto get_opponent_pawn_attacks(const Position& position) noexcept
        -> Bitboard
    {
        using chess::moves::patterns::pawn_attacks;

        if (position.is_white_to_move())
            return pawn_attacks<Color::Black>(position.their_pieces().pawns);

        return pawn_attacks<Color::White>(position.their_pieces().pawns);
    }

    using ScoredMove = std::pair<int, Move>;

    // scoring a move can be expensive (it makes the move & probes the TT), so we
    // score each move once up front instead of in the sort's comparison function
    template <typename ScoreFunc>
    void sort_by_score(const std::span<Move> moves, ScoreFunc&& scoreFunc)
    {
        assert(moves.size() <= chess::moves::MAX_MOVES);

        std::array<ScoredMove, chess::moves::MAX_MOVES> scored { };

        const auto scoredMoves = std::span { scored }.first(moves.size());

        std::ranges::transform(
            moves, scoredMoves.begin(),
            [&scoreFunc](const Move move) {
                return ScoredMove { scoreFunc(move), move };
            });

        // std::sort orders equal elements differently with each standard library, which
        // made bench & the search itself differ between platforms
        util::sort::portable_sort(
            scoredMoves,
            [](const ScoredMove& first, const ScoredMove& second) {
                return first.first > second.first;
            });

        std::ranges::transform(scoredMoves, moves.begin(), &ScoredMove::second);
    }

    using Category = MoveOrderer::Category;
    using Node     = MoveOrderer::Node;

    [[nodiscard]] auto category_of(const Position& position, const Move move, const Node& node) -> Category
    {
        if (node.ttMove.has_value() and *node.ttMove == move)
            return Category::TTMove;

        if (position.is_capture(move))
            return eval::see(position, move) >= 0 ? Category::GoodCapture : Category::BadCapture;

        if (std::ranges::contains(node.killers, move))
            return Category::Killer;

        return Category::Quiet;
    }

    // the most valuable victim first, then the capture history
    [[nodiscard]] auto capture_score(const Position& position, const Move move, const HistoryTable& history) noexcept -> int
    {
        const auto captured = captured_type(position, move);

        return (VICTIM_MULTIPLIER * piece_values::get(captured))
             + (history.get_capture(position.is_white_to_move(), move, captured) / HISTORY_DIVISOR);
    }

    // higher scored moves will be searched first
    [[nodiscard]] auto move_score(
        const Position& position, const Move move, const Node node, const Bitboard opponentPawnAttacks,
        const TranspositionTable& transTable, const HistoryTable& history, const ContinuationHistory& continuationHistory)
        -> int
    {
        auto score { 0 };

        switch (category_of(position, move, node)) {
            case Category::TTMove:
                return TT_MOVE_SCORE;

            // within each class of captures, they're ordered by victim value, then capture history
            case Category::GoodCapture:
                score += GOOD_CAPTURE_BASE + capture_score(position, move, history);
                break;

            case Category::BadCapture:
                score += BAD_CAPTURE_BASE + capture_score(position, move, history);
                break;

            case Category::Killer:
                score += KILLER_BASE;
                break;

            default             : [[fallthrough]];
            case Category::Quiet: {
                // promotions are ordered by the promoted piece's value below instead
                if (move.promoted_type().has_value())
                    break;

                const bool whiteToMove = position.is_white_to_move();

                // the main & continuation histories count equally. prevMove was played by the
                // opponent, & ownPrevMove by the side to move
                const auto historyScore = history.get(whiteToMove, move)
                                        + continuationHistory.get(not whiteToMove, node.prevMove, whiteToMove, move)
                                        + continuationHistory.get(whiteToMove, node.ownPrevMove, whiteToMove, move);

                score += historyScore / HISTORY_DIVISOR;
                break;
            }
        }

        if (const auto prom = move.promoted_type()) {
            score += PROMOTION_MULTIPLIER * piece_values::get(prom.value());
        } else if (move.piece() != PieceType::Pawn) {
            if (move.is_castling()) {
                score += CASTLING_BONUS;
            } else if (opponentPawnAttacks.test(move.to())) {
                // penalize moving a piece to a square attacked by an opponent pawn
                score -= PAWN_CONTROLS_PENALTY;
            }
        }

        const auto posAfterMove = after_move(position, move);

        // look up the stored record of the resulting position
        if (const auto record = transTable.find(posAfterMove)) {
            switch (record->evalType) {
                using enum EvalType;

                case Exact: score += PV_NODE_BONUS; break;
                case Beta : score -= CUT_NODE_PENALTY; break;
                default   : [[fallthrough]];
                case Alpha: break;
            }
        }

        if (posAfterMove.is_check())
            score += CHECK_BONUS;

        return score;
    }

} // namespace

auto captured_type(const Position& position, const Move move) noexcept -> PieceType
{
    return position.their_pieces().get_piece_on(move.to()).value_or(PieceType::Pawn);
}

auto MoveOrderer::categorize(const Position& position, const Move move, const Node& node) -> Category
{
    return category_of(position, move, node);
}

void MoveOrderer::order(const Position& position, const std::span<Move> moves, const Node& node) const
{
    const auto opponentPawnAttacks = get_opponent_pawn_attacks(position);

    // the node is copied, so the compiler knows it can't change while scoring. Using it by
    // reference made bench about 1% slower
    sort_by_score(moves, [this, &position, node, opponentPawnAttacks](const Move move) {
        return move_score(position, move, node, opponentPawnAttacks, transTable, history, continuationHistory);
    });
}

void MoveOrderer::order_captures(const Position& position, const std::span<Move> moves) const
{
    sort_by_score(moves, [this, &position](const Move move) {
        return capture_score(position, move, history);
    });
}

} // namespace ben_bot::search
