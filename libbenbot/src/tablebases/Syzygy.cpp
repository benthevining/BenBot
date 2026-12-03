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
#include <cstddef> // IWYU pragma: keep - for size_t
#include <cstdint>
#include <libbenbot/tablebases/Syzygy.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tbprobe.h>
#include <utility>

namespace ben_bot::syzygy {

namespace {

    using chess::game::Position;
    using PieceType = chess::pieces::Type;

    // the position, in the form that Fathom's probing functions take it
    struct FathomPosition final {
        std::uint64_t white { };
        std::uint64_t black { };
        std::uint64_t kings { };
        std::uint64_t queens { };
        std::uint64_t rooks { };
        std::uint64_t bishops { };
        std::uint64_t knights { };
        std::uint64_t pawns { };
        unsigned      rule50 { };
        unsigned      ep { };
        bool          whiteToMove { };
    };

    // returns nullopt if the tablebases can't have this position: it has too many pieces, or
    // either side can still castle
    [[nodiscard]] auto to_fathom(const Position& position) -> std::optional<FathomPosition>
    {
        if (position.whiteCastlingRights.either() or position.blackCastlingRights.either())
            return std::nullopt;

        const auto& white = position.whitePieces;
        const auto& black = position.blackPieces;

        const auto occupied = white.occupied | black.occupied;

        if (occupied.count() > largest())
            return std::nullopt;

        return FathomPosition {
            .white       = white.occupied.to_int(),
            .black       = black.occupied.to_int(),
            .kings       = (white.king | black.king).to_int(),
            .queens      = (white.queens | black.queens).to_int(),
            .rooks       = (white.rooks | black.rooks).to_int(),
            .bishops     = (white.bishops | black.bishops).to_int(),
            .knights     = (white.knights | black.knights).to_int(),
            .pawns       = (white.pawns | black.pawns).to_int(),
            .rule50      = position.halfmoveClock,
            .ep          = position.enPassantTargetSquare.has_value()
                             ? static_cast<unsigned>(position.enPassantTargetSquare->index())
                             : 0u,
            .whiteToMove = position.is_white_to_move()
        };
    }

    [[nodiscard]] auto promoted_type(const unsigned fathomPromotion) noexcept -> std::optional<PieceType>
    {
        switch (fathomPromotion) {
            case TB_PROMOTES_QUEEN : return PieceType::Queen;
            case TB_PROMOTES_ROOK  : return PieceType::Rook;
            case TB_PROMOTES_BISHOP: return PieceType::Bishop;
            case TB_PROMOTES_KNIGHT: return PieceType::Knight;
            default                : return std::nullopt;
        }
    }

} // namespace

auto init(const std::string_view path) -> size_t
{
    // Fathom needs a null-terminated string
    const std::string pathStr { path };

    // this only fails if Fathom couldn't allocate memory, in which case no tablebases are loaded
    if (not tb_init(pathStr.c_str()))
        return 0uz;

    return largest();
}

auto largest() noexcept -> size_t
{
    return static_cast<size_t>(TB_LARGEST);
}

auto probe_wdl(const Position& position) -> std::optional<WDL>
{
    // Fathom only probes positions just after a capture or pawn move
    if (position.halfmoveClock != 0)
        return std::nullopt;

    const auto pos = to_fathom(position);

    if (not pos.has_value())
        return std::nullopt;

    const auto result = tb_probe_wdl(
        pos->white, pos->black, pos->kings, pos->queens, pos->rooks, pos->bishops, pos->knights, pos->pawns,
        pos->rule50, 0u, pos->ep, pos->whiteToMove);

    if (result == TB_RESULT_FAILED)
        return std::nullopt;

    return static_cast<WDL>(result);
}

auto rank_root_moves(
    const Position& position,
    const bool      useRule50,
    const bool      hasRepeated)
    -> std::optional<RootRanking>
{
    const auto pos = to_fathom(position);

    if (not pos.has_value())
        return std::nullopt;

    const auto legalMoves = chess::moves::generate(position);

    if (legalMoves.empty())
        return std::nullopt;

    // this is about 100 KB, so it goes on the heap
    const auto results = std::make_unique<TbRootMoves>();

    RootRanking ranking;

    ranking.usedDTZ = tb_probe_root_dtz(
                          pos->white, pos->black, pos->kings, pos->queens, pos->rooks, pos->bishops,
                          pos->knights, pos->pawns, pos->rule50, 0u, pos->ep, pos->whiteToMove,
                          hasRepeated, useRule50, results.get())
                   != 0;

    if (not ranking.usedDTZ) {
        *results = { };

        if (tb_probe_root_wdl(
                pos->white, pos->black, pos->kings, pos->queens, pos->rooks, pos->bishops,
                pos->knights, pos->pawns, pos->rule50, 0u, pos->ep, pos->whiteToMove,
                useRule50, results.get())
            == 0) {
            return std::nullopt;
        }
    }

    // Fathom generates its own moves, so each one is matched to one of our legal moves by its
    // squares & promoted type. This way we never have to build a Move by hand (which would be
    // easy to get wrong for en passant & castling)
    for (const auto& rootMove : std::span { results->moves, results->size }) {
        const auto from     = TB_MOVE_FROM(rootMove.move);
        const auto to       = TB_MOVE_TO(rootMove.move);
        const auto promoted = promoted_type(TB_MOVE_PROMOTES(rootMove.move));

        const auto match = std::ranges::find_if(legalMoves, [from, to, promoted](const chess::moves::Move& move) {
            return std::cmp_equal(move.from().index(), from)
               and std::cmp_equal(move.to().index(), to)
               and move.promoted_type() == promoted;
        });

        // every move that Fathom ranks should be legal, but if one isn't, the ranking can't be trusted
        if (match == legalMoves.end())
            return std::nullopt;

        ranking.moves.push_back({ .move = *match, .rank = rootMove.tbRank });
    }

    if (ranking.moves.size() != legalMoves.size())
        return std::nullopt;

    std::ranges::stable_sort(ranking.moves, std::ranges::greater { }, &RankedMove::rank);

    return ranking;
}

} // namespace ben_bot::syzygy
