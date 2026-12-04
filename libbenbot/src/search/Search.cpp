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

// Search features:
// Alpha-beta pruning
// Iterative deepening
// Quiescence search
// Principal variation search
// Reverse futility pruning
// Null move pruning
// Killer moves
// Mate distance pruning
// MultiPV
// Static exchange evaluation
// Late move reductions
// Futility pruning
// Check extensions
// History heuristic
// Continuation history (1 ply)
// Pawn correction history
// Late move pruning
// SEE pruning
// Internal iterative reductions
// Delta pruning
// Razoring
// Aspiration windows
// ProbCut

#include "search/MoveOrdering.hpp"
#include "search/TimeManagement.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cmath>   // IWYU pragma: keep - for std::max(), std::log()
#include <cstddef> // IWYU pragma: keep - for size_t
#include <functional>
#include <iterator>
#include <libbenbot/data-structures/ContinuationHistory.hpp>
#include <libbenbot/data-structures/CorrectionHistory.hpp>
#include <libbenbot/data-structures/HistoryTable.hpp>
#include <libbenbot/data-structures/KillerMoves.hpp>
#include <libbenbot/data-structures/PawnTable.hpp>
#include <libbenbot/data-structures/SearchStack.hpp>
#include <libbenbot/data-structures/TranspositionTable.hpp>
#include <libbenbot/eval/DefaultWeights.hpp>
#include <libbenbot/eval/Evaluation.hpp>
#include <libbenbot/eval/Material.hpp>
#include <libbenbot/eval/SEE.hpp>
#include <libbenbot/eval/Score.hpp>
#include <libbenbot/search/Bounds.hpp>
#include <libbenbot/search/Constants.hpp>
#include <libbenbot/search/Context.hpp>
#include <libbenbot/search/Result.hpp>
#include <libbenbot/search/Worker.hpp>
#include <libbenbot/tablebases/Syzygy.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libutil/Threading.hpp>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace ben_bot::search {

// tablebase scores are based on the ply from the root, so they must cover every ply the search can reach
static_assert(std::cmp_greater_equal(eval::MAX_TB_PLY, MAX_PLY));

using chess::moves::MoveList;
using std::size_t;

namespace {

    using eval::Score;
    namespace piece_values = eval::piece_values;

    // null move pruning is only tried when at least this much depth is left
    inline constexpr auto NMP_MIN_DEPTH { 3uz };

    // ProbCut is only done with at least this much depth left. Its verification search is 4 plies
    // shallower than the node, which is the most that recurse() can reduce at this depth
    inline constexpr auto PROBCUT_MIN_DEPTH { 5uz };

    // ProbCut looks for a capture that beats beta by this much
    inline constexpr auto PROBCUT_MARGIN { 200 };

    // tablebase results are stored in the transposition table with this much more depth than
    // was left, the same as Stockfish
    inline constexpr auto TB_TT_DEPTH_BONUS { 6uz };

    // futility pruning is only done with at most this much depth left
    inline constexpr auto FP_MAX_DEPTH { 2uz };

    // razoring is only done at this depthLeft or less. At depthLeft 2, it pruned the quiet
    // mating line in one of the MatePV unit test's positions, where we're far behind in material
    inline constexpr auto RAZOR_MAX_DEPTH { 1uz };

    // razoring margin: if the static eval is this far below alpha, we only verify the
    // fail low with a quiescence search
    [[nodiscard]] constexpr auto razor_margin(const size_t depthLeft) noexcept -> int
    {
        return 250 + (200 * static_cast<int>(depthLeft + 1uz));
    }

    // late move pruning is only done with at most this much depth left
    inline constexpr auto LMP_MAX_DEPTH { 7uz };

    // the number of moves to search before late move pruning starts skipping quiet moves.
    // This uses depth as other engines count it, where a frontier node (depthLeft == 0) is
    // depth 1. It uses integer maths only, so that bench is the same on every platform.
    [[nodiscard]] constexpr auto lmp_move_count(const size_t depthLeft) noexcept -> size_t
    {
        const auto depth = depthLeft + 1uz;

        return 3uz + (depth * depth);
    }

    static_assert(lmp_move_count(0uz) == 4uz);
    static_assert(lmp_move_count(1uz) == 7uz);
    static_assert(lmp_move_count(2uz) == 12uz);
    static_assert(lmp_move_count(3uz) == 19uz);
    static_assert(lmp_move_count(4uz) == 28uz);
    static_assert(lmp_move_count(5uz) == 39uz);
    static_assert(lmp_move_count(6uz) == 52uz);
    static_assert(lmp_move_count(LMP_MAX_DEPTH) == 67uz);

    // SEE pruning is only done with at most this much depth left
    inline constexpr auto SEE_PRUNING_MAX_DEPTH { 7uz };

    // moves whose SEE is below this are skipped by SEE pruning. This uses depth as other
    // engines count it, where a frontier node (depthLeft == 0) is depth 1. The thresholds are
    // never positive and never go up with depth, so a move pruned at some depth would also be
    // pruned at every lower depth (for captures, down to the quiescence search's SEE < 0 skip).
    // Captures use a linear threshold: for example, a knight taking a pawn that's defended by
    // a pawn (SEE -220) is pruned at depths 1 and 2. Quiet moves use a quadratic one, so that
    // they're pruned more readily very close to the horizon, where a quiet move has little time
    // to make up for the material it loses, but less readily further away: a quiet move that
    // hangs a pawn (SEE -100) is pruned at depths 1 and 2, a minor piece at depths 1 to 4, and
    // a rook at depths 1 to 5.
    [[nodiscard]] constexpr auto see_pruning_threshold(
        const size_t depthLeft, const bool quiet) noexcept -> int
    {
        const auto depth = static_cast<int>(depthLeft) + 1;

        if (quiet)
            return -15 * depth * depth;

        return -100 * depth;
    }

    static_assert(see_pruning_threshold(0uz, false) == -100);
    static_assert(see_pruning_threshold(1uz, false) == -200);
    static_assert(see_pruning_threshold(2uz, false) == -300);
    static_assert(see_pruning_threshold(3uz, false) == -400);
    static_assert(see_pruning_threshold(4uz, false) == -500);
    static_assert(see_pruning_threshold(5uz, false) == -600);
    static_assert(see_pruning_threshold(6uz, false) == -700);
    static_assert(see_pruning_threshold(SEE_PRUNING_MAX_DEPTH, false) == -800);

    static_assert(see_pruning_threshold(0uz, true) == -15);
    static_assert(see_pruning_threshold(1uz, true) == -60);
    static_assert(see_pruning_threshold(2uz, true) == -135);
    static_assert(see_pruning_threshold(3uz, true) == -240);
    static_assert(see_pruning_threshold(4uz, true) == -375);
    static_assert(see_pruning_threshold(5uz, true) == -540);
    static_assert(see_pruning_threshold(6uz, true) == -735);
    static_assert(see_pruning_threshold(SEE_PRUNING_MAX_DEPTH, true) == -960);

    // a lower bound on the SEE of a capture or promotion, without playing out the exchange:
    // the side making the move can always stop after the opponent's first recapture, so it
    // can't do worse than winning what it takes and then losing the piece it moved there
    [[nodiscard]] auto see_lower_bound(const Position& position, const Move move) noexcept -> int
    {
        const int captured = position.is_en_passant(move)
                               ? piece_values::PAWN
                               : position.their_pieces()
                                     .get_piece_on(move.to())
                                     .transform(piece_values::get)
                                     .value_or(eval::Value { 0 });

        // a promoted piece gains (promoted - pawn), then the promoted piece can be lost
        if (move.is_promotion())
            return captured - piece_values::PAWN;

        return captured - piece_values::get(move.piece());
    }

    // internal iterative reductions are only done with at least this much depth left
    inline constexpr auto IIR_MIN_DEPTH { 4uz };

    // moves that give check are only extended up to this ply. Reaching MAX_PLY aborts
    // the entire search, so this stops long sequences of checks from getting there.
    inline constexpr auto MAX_EXTENSION_PLY { MAX_PLY / 4uz };

    // in the quiescence search, a capture is skipped if winning the captured piece for
    // free (plus any promotion gain) still leaves us more than this margin below alpha
    inline constexpr auto DELTA_MARGIN { 200 };

    // used as a zugzwang guard for null move pruning, and to turn off delta pruning in the
    // late endgame: returns true if the side to move has at least 2 non-pawn pieces.
    // Allowing a single minor piece misses zugzwang mates (see the MatePV unit test).
    [[nodiscard]] auto has_enough_non_pawn_material(const Position& position) noexcept -> bool
    {
        const auto& pieces = position.is_white_to_move()
                               ? position.pieces_for<chess::pieces::Color::White>()
                               : position.pieces_for<chess::pieces::Color::Black>();

        return (pieces.knights | pieces.bishops | pieces.rooks | pieces.queens).count() >= 2uz;
    }

    // returns the static eval plus the correction history's adjustment for this position's pawns,
    // kept out of the mate & tablebase score ranges
    [[nodiscard]] auto corrected_eval(
        const Position& position, const Score rawEval, const CorrectionHistory& correctionHistory) noexcept
        -> Score
    {
        static constexpr int maxEval = eval::TB_WIN_IN_MAX_PLY - 1;

        const auto corrected = static_cast<int>(rawEval.value)
                             + correctionHistory.get(position.is_white_to_move(), position.pawnHash);

        return Score { static_cast<eval::Value>(std::clamp(corrected, -maxEval, maxEval)) };
    }

    // used for debug assertions: returns true if the given move could have been the last move
    // played to reach this position, i.e. the piece it moved (or promoted to) is on its target
    // square & belongs to the side that just moved. Null moves are always allowed.
    [[nodiscard, maybe_unused]] auto could_be_last_move(const Position& position, const Move move) noexcept -> bool
    {
        if (move.is_null())
            return true;

        const auto expected = move.promoted_type().value_or(move.piece());

        return position.their_pieces().get_piece_on(move.to()) == expected;
    }

    struct Stats final {
        size_t nodesSearched { 0uz };
        size_t transTableHits { 0uz };
        size_t staticEvals { 0uz };
        size_t betaCutoffs { 0uz };
        size_t mdpCutoffs { 0uz }; // cutoffs due to mate distance pruning
        size_t tbHits { 0uz };     // successful Syzygy tablebase probes
        size_t qDepth { 0uz };     // max depth reached by any quiescence search

        // nodes spent searching the best root move of the first line, & all the root moves of
        // the first line, used by the time management. With an aspiration window, these only
        // count the last search of the first line, not the ones that failed
        size_t bestMoveNodes { 0uz };
        size_t firstLineNodes { 0uz };

        // adds another root search's counts to these, for the totals over the whole search.
        // The time management counts aren't added, since they only mean anything per iteration
        void add(const Stats& other) noexcept
        {
            nodesSearched += other.nodesSearched;
            transTableHits += other.transTableHits;
            staticEvals += other.staticEvals;
            betaCutoffs += other.betaCutoffs;
            mdpCutoffs += other.mdpCutoffs;
            tbHits += other.tbHits;
            qDepth = std::max(qDepth, other.qDepth);
        }
    };

    // aspiration windows are only used once this many iterations have been completed
    constexpr auto ASPIRATION_MIN_DEPTH { 4uz };

    // the window's initial half-width is this many centipawns, plus more for bigger scores (see
    // aspiration_delta()). Each time the search fails, the window is widened on the side that
    // failed by delta, & delta grows by half
    constexpr auto ASPIRATION_BASE_DELTA { 10 };

    // past this score (either way), the window is opened all the way on that side, since the
    // score is big enough that it's probably winning or losing anyway, or heading for a mate
    constexpr auto ASPIRATION_MAX_SCORE { 500 };

    // each fail high reduces the depth of the re-search by 1, up to this many plies
    constexpr auto ASPIRATION_MAX_FAIL_HIGH_REDUCTION { 3uz };

    // scores far from 0 swing more between iterations, so they get a wider window: 10cp up to
    // 127, 15 at 300 & 25 at 500. This uses integer maths only, so that bench is the same
    // on every platform
    [[nodiscard]] constexpr auto aspiration_delta(const int score) noexcept -> int
    {
        return ASPIRATION_BASE_DELTA + ((score * score) / 16384);
    }

    static_assert(aspiration_delta(0) == 10);
    static_assert(aspiration_delta(100) == 10);
    static_assert(aspiration_delta(-300) == 15);
    static_assert(aspiration_delta(ASPIRATION_MAX_SCORE) == 25);

    // late move reductions table, indexed by [depth][move index]
    // the formula is similar to Ethereal's: see https://www.chessprogramming.org/Late_Move_Reductions
    constexpr auto LMR_TABLE_SIZE { 64uz };

    using LMRTable = std::array<std::array<size_t, LMR_TABLE_SIZE>, LMR_TABLE_SIZE>;

    const auto lmrTable = [] {
        LMRTable table { };

        for (auto depth = 1uz; depth < LMR_TABLE_SIZE; ++depth) {
            for (auto moveIdx = 1uz; moveIdx < LMR_TABLE_SIZE; ++moveIdx) {
                table[depth][moveIdx] = static_cast<size_t>(
                    0.78 + (std::log(static_cast<double>(depth)) * std::log(static_cast<double>(moveIdx)) / 2.47));
            }
        }

        return table;
    }();

    [[nodiscard]] auto lmr_table_lookup(const size_t depth, const size_t moveIdx) noexcept -> size_t
    {
        static constexpr auto MAX_IDX = LMR_TABLE_SIZE - 1uz;

        return lmrTable[std::min(depth, MAX_IDX)][std::min(moveIdx, MAX_IDX)];
    }

    struct PvList final {
        void update(const Move move, const PvList& child)
        {
            moves.front() = move;

            std::copy_n(
                child.moves.begin(), child.length,
                std::next(moves.begin()));

            length = child.length + 1uz;

            assert(std::cmp_less_equal(length, moves.size()));
        }

        void reset() noexcept { length = 0uz; }

        void to_movelist(MoveList& list) const
        {
            std::copy_n(
                moves.begin(), length,
                std::back_inserter(list));
        }

    private:
        std::array<Move, MAX_PLY> moves { };

        size_t length { 0uz };
    };

    // when & how the search probes the Syzygy tablebases
    struct TablebaseSettings final {
        // positions with at most this many pieces are probed. 0 turns probing off
        size_t cardinality { 0uz };

        // positions with exactly `cardinality` pieces are only probed with at least this much depth left
        size_t probeDepth { 1uz };

        // if true, cursed wins & blessed losses (which the 50-move rule turns into draws) are draws
        bool rule50 { true };

        [[nodiscard]] static auto from(const Options& options) -> TablebaseSettings
        {
            return {
                .cardinality = std::min(options.syzygyProbeLimit, syzygy::largest()),
                .probeDepth  = options.syzygyProbeDepth,
                .rule50      = options.syzygy50MoveRule
            };
        }
    };

    struct TablebaseScore final {
        Score    score;
        EvalType bound;
    };

    // converts a WDL probe result to a score, & whether it's exact or a bound. A TB win is a
    // lower bound, since a real mate might be found below it, & a TB loss is an upper bound.
    // Cursed wins & blessed losses are scored just above or below a draw, so that the side
    // that's better still tries to win if the other side makes a mistake
    [[nodiscard]] auto tablebase_score(
        const syzygy::WDL wdl, const bool rule50, const size_t plyFromRoot) noexcept -> TablebaseScore
    {
        using syzygy::WDL;

        switch (wdl) {
            case WDL::Win : return { Score::tb_win(plyFromRoot), EvalType::Beta };
            case WDL::Loss: return { Score::tb_loss(plyFromRoot), EvalType::Alpha };

            case WDL::CursedWin:
                return rule50 ? TablebaseScore { Score { 2 }, EvalType::Exact }
                              : TablebaseScore { Score::tb_win(plyFromRoot), EvalType::Beta };

            case WDL::BlessedLoss:
                return rule50 ? TablebaseScore { Score { -2 }, EvalType::Exact }
                              : TablebaseScore { Score::tb_loss(plyFromRoot), EvalType::Alpha };

            default       : [[fallthrough]];
            case WDL::Draw: return { Score { eval::DRAW }, EvalType::Exact };
        }
    }

    // encapsulates the arguments to the recursive alpha/beta call
    struct AlphaBetaContext final {
        AlphaBetaContext(
            const Bounds bnd, const Position& pos,
            const size_t depthToSearch, const size_t ply,
            TranspositionTable& trans, Interrupter& inter, Stats& statsToUse,
            PvList& parentPV, KillerMoves& killers, HistoryTable& hist,
            ContinuationHistory& contHist, CorrectionHistory& corrHist,
            PawnTable& pawns, const TablebaseSettings& tbSettings, SearchStackEntry* stackEntry)
            : bounds { bnd }
            , position { pos }
            , depthLeft { depthToSearch }
            , plyFromRoot { ply }
            , transTable { trans }
            , interrupter { inter }
            , stats { statsToUse }
            , killerMoves { killers }
            , history { hist }
            , continuationHistory { contHist }
            , correctionHistory { corrHist }
            , pv { parentPV }
            , pawnTable { pawns }
            , tablebases { tbSettings }
            , ss { stackEntry }
        {
            assert(ss != nullptr);
            assert(could_be_last_move(position, ss->move));
        }

        AlphaBetaContext(const AlphaBetaContext&)            = default;
        AlphaBetaContext& operator=(const AlphaBetaContext&) = delete;

        template <bool PVNode>
        [[nodiscard]] auto alpha_beta() -> Score // NOLINT(readability-function-cognitive-complexity)
        {
            if (interrupter.should_abort(plyFromRoot))
                return { };

            transTable.prefetch(position);

            // it's important that we do this check before probing the transposition table,
            // because the table only contains static evaluations and doesn't consider game
            // history, so its stored evaluations can't detect threefold repetition draws
            if (position.is_threefold_repetition())
                return { };

            if (const auto cutoff = bounds.mate_distance_pruning(plyFromRoot)) {
                ++stats.mdpCutoffs;
                return cutoff.value();
            }

            // looked up once, & used for the cutoff below, IIR & move ordering
            const auto ttEntry = transTable.find(position);

            const auto ttMove = ttEntry.and_then(&TTData::bestMove);

            // check if this position has been searched before to at
            // least this depth and within these bounds for non-PV nodes
            if constexpr (not PVNode) {
                if (ttEntry.has_value()) {
                    if (const auto value = TranspositionTable::probe_eval(*ttEntry, depthLeft, bounds, plyFromRoot)) {
                        ++stats.transTableHits;
                        return { value->first };
                    }
                }
            }

            if (position.is_draw()) {
                transTable.store(
                    position, { .searchedDepth = depthLeft,
                                  .eval        = eval::DRAW,
                                  .evalType    = EvalType::Exact,
                                  .bestMove    = std::nullopt });

                return { };
            }

            // in PV nodes, a tablebase result that doesn't cause a cutoff still bounds the score
            // that the search returns, since the search might not see as far as the tablebases
            [[maybe_unused]] std::optional<Score> tbFloor;
            [[maybe_unused]] std::optional<Score> tbCeiling;

            // Syzygy tablebases. Probes of positions with as many pieces as the largest tables are
            // the most expensive, so those are only done with enough depth left. If the result
            // doesn't cause a cutoff, the node is searched as usual
            if (const auto pieces = position.whitePieces.occupied.count() + position.blackPieces.occupied.count();
                pieces <= tablebases.cardinality
                and (pieces < tablebases.cardinality or depthLeft >= tablebases.probeDepth)) {
                if (const auto wdl = syzygy::probe_wdl(position)) {
                    ++stats.tbHits;

                    const auto [score, bound] = tablebase_score(*wdl, tablebases.rule50, plyFromRoot);

                    if (bound == EvalType::Exact
                        or (bound == EvalType::Beta and score >= bounds.beta)
                        or (bound == EvalType::Alpha and score <= bounds.alpha)) {
                        // the result is exact whatever the depth, so it's stored deeper than we'll search
                        transTable.store(
                            position, { .searchedDepth = std::min(depthLeft + TB_TT_DEPTH_BONUS, MAX_DEPTH),
                                          .eval        = score.to_tt(plyFromRoot),
                                          .evalType    = bound,
                                          .bestMove    = std::nullopt });

                        return score;
                    }

                    if constexpr (PVNode) {
                        if (bound == EvalType::Beta) {
                            tbFloor      = score;
                            bounds.alpha = std::max(bounds.alpha, score);
                        } else {
                            tbCeiling = score;
                        }
                    }
                }
            }

            const bool inCheck = position.is_check();

            // internal iterative reductions: with no TT move our move ordering is probably poor,
            // so search this node one ply shallower. The next visit should then have a TT move.
            if (not inCheck
                and depthLeft >= IIR_MIN_DEPTH
                and not ttMove.has_value())
                --depthLeft;

            // set to true if quiet moves after the first one can't raise alpha
            bool futilityPruning = false;

            // nodes in check don't have a static eval. Every other node works it out, PV nodes
            // included, and stores it before any children are searched, so that the nodes 2 & 4
            // plies below this one can tell whether they're improving on it. The stored eval
            // includes the correction history's adjustment, & the uncorrected eval is kept to
            // update the correction history once this node has been searched
            std::optional<Score> rawEval;

            if (not inCheck) {
                rawEval        = eval::evaluate(position, &pawnTable);
                ss->staticEval = corrected_eval(position, *rawEval, correctionHistory);
            }

            if constexpr (not PVNode) {
                if (not inCheck) {
                    const auto staticEval = refined_eval(ss->staticEval.value(), ttEntry);

                    // reverse futility pruning
                    const auto margin = 80 * static_cast<int>(depthLeft);

                    if (std::cmp_greater_equal(staticEval.value, bounds.beta.value + margin))
                        return staticEval;

                    // razoring: near the horizon, if the static eval is far below alpha, a quiet
                    // move is very unlikely to make up the difference, so if the quiescence search
                    // also fails low, we trust it. This uses a copy of this node, since the
                    // quiescence search raises its own alpha to the stand pat score
                    if (depthLeft <= RAZOR_MAX_DEPTH
                        and not bounds.alpha.is_decisive()
                        and std::cmp_less(staticEval.value + razor_margin(depthLeft), bounds.alpha.value)) {
                        auto qNode = *this;

                        const auto score = qNode.quiescence<false>();

                        if (interrupter.was_aborted())
                            return { };

                        if (score <= bounds.alpha and not score.is_decisive())
                            return score;
                    }

                    // null move pruning: if we can pass our turn and still fail high in a
                    // reduced-depth search, this node is almost certainly a cutoff
                    if (nullMoveAllowed
                        and depthLeft >= NMP_MIN_DEPTH
                        and staticEval >= bounds.beta
                        and not bounds.beta.is_decisive()
                        and has_enough_non_pawn_material(position)) {
                        const auto reduction = 3uz + (depthLeft / 3uz); // includes the 1 ply for the null move itself

                        const auto score = -recurse_null(reduction).alpha_beta<false>();

                        if (interrupter.was_aborted())
                            return { };

                        // a mate or tablebase score from the null move search is unproven, so we
                        // return beta instead
                        if (score >= bounds.beta)
                            return score.is_decisive() ? bounds.beta : score;
                    }

                    // ProbCut: if a capture beats beta by a margin in a shallower search, the full
                    // depth search would very likely fail high too
                    if (depthLeft >= PROBCUT_MIN_DEPTH and not bounds.beta.is_decisive()) {
                        if (const auto score = probcut(staticEval, ttEntry))
                            return *score;

                        if (interrupter.was_aborted())
                            return { };
                    }

                    // futility pruning: near the horizon, if a quiet move would need to gain
                    // more than the margin to raise alpha, don't bother searching it
                    if (depthLeft <= FP_MAX_DEPTH and not bounds.alpha.is_decisive()) {
                        const auto fpMargin = 100 + (80 * static_cast<int>(depthLeft));

                        futilityPruning = std::cmp_less_equal(staticEval.value + fpMargin, bounds.alpha.value);
                    }
                }
            }

            auto moves = chess::moves::generate(position);

            if (moves.empty() and inCheck) {
                const auto score = Score::mate(plyFromRoot);

                transTable.store(
                    position, { .searchedDepth = depthLeft,
                                  .eval        = score.to_tt(plyFromRoot),
                                  .evalType    = EvalType::Exact,
                                  .bestMove    = std::nullopt });

                return score;
            }

            detail::order_moves_for_search(
                position, moves, transTable, ttMove, killerMoves.get(plyFromRoot), history,
                continuationHistory, ss->move, std::prev(ss)->move);

            auto evalType { EvalType::Alpha };

            std::optional<Move> bestMove;

            // the best score of any move searched so far, which may be below alpha. The search is
            // fail-soft, so this (rather than alpha or beta) is what the node returns
            std::optional<Score> bestScore;

            const auto killers = killerMoves.get(plyFromRoot);

            auto nextMoveIdx { 0uz };

            // quiet moves & captures that were searched without causing a cutoff
            MoveList quietsSearched;
            MoveList capturesSearched;

            const bool lateMovePruning = depthLeft <= LMP_MAX_DEPTH and not inCheck;

            // always at least 4, so the first move is never pruned
            const auto lmpCount = lmp_move_count(depthLeft);

            const bool seePruning = depthLeft <= SEE_PRUNING_MAX_DEPTH and not inCheck;

            const auto captureSeeThreshold = see_pruning_threshold(depthLeft, false);
            const auto quietSeeThreshold   = see_pruning_threshold(depthLeft, true);

            for (const auto move : moves) {
                const auto moveIdx  = nextMoveIdx++;
                const auto childPos = after_move(position, move);

                // the search is fail-soft, so if every move searched so far gets mated (or loses a
                // tablebase ending), that score is what this node returns. If we pruned the other
                // moves, that would claim a loss that hasn't been proven, so we don't prune until
                // we've found a better move
                const bool bestIsLosingMate = bestScore.has_value() and bestScore->is_decisive_loss();

                if (futilityPruning and moveIdx > 0uz
                    and not bestIsLosingMate
                    and position.is_quiet(move) and not childPos.is_check())
                    continue;

                // late move pruning: near the horizon, once we've searched enough moves, the
                // remaining quiet moves are unlikely to raise alpha, so we skip them
                if (lateMovePruning and moveIdx >= lmpCount
                    and not bounds.alpha.is_decisive_loss()
                    and not bestIsLosingMate
                    and position.is_quiet(move)
                    and not std::ranges::contains(killers, move)
                    and not childPos.is_check())
                    continue;

                // SEE pruning: near the horizon, skip moves that lose too much material once all
                // recaptures are played out. For captures, we only call see() if the cheap lower
                // bound can't rule this out, so captures of equal or more valuable pieces never pay
                // for it. Killers aren't exempt (unlike in LMP): a move that loses material by SEE
                // isn't saved by having caused a cutoff in a sibling position
                if (seePruning and moveIdx > 0uz
                    and not bounds.alpha.is_decisive_loss()
                    and not bestIsLosingMate
                    and not childPos.is_check()) {
                    if (position.is_quiet(move)) {
                        if (eval::see(position, move) < quietSeeThreshold)
                            continue;
                    } else if (see_lower_bound(position, move) < captureSeeThreshold
                               and eval::see(position, move) < captureSeeThreshold) {
                        continue;
                    }
                }

                if constexpr (PVNode) {
                    childPV.reset();
                }

                const auto eval = [this, move, &childPos, inCheck, killers, moveIdx] {
                    // check extensions: search moves that give check one ply deeper, so that
                    // we don't drop into the quiescence search in the middle of a forcing line
                    const auto extension = childPos.is_check() and plyFromRoot < MAX_EXTENSION_PLY
                                             ? 1uz
                                             : 0uz;

                    if (depthLeft + extension == 0uz)
                        return -recurse(childPos, move).quiescence<PVNode>();

                    // late move reductions: search moves late in the ordering at a reduced depth
                    // with a null window, and only re-search at full depth if they beat alpha
                    if (const size_t reduction = get_reduction<PVNode>(move, childPos, moveIdx, inCheck, killers);
                        reduction > 0uz) {
                        const auto reducedScore = -recurse(childPos, move, true, reduction, extension).alpha_beta<false>();

                        if (reducedScore <= bounds.alpha)
                            return reducedScore;
                    }

                    // only the first move gets a full window. Waiting for a move to raise alpha
                    // instead means that in a PV node where every move fails low, every move is
                    // searched as a PV node.
                    if (moveIdx == 0uz)
                        return -recurse(childPos, move, false, 0uz, extension).alpha_beta<PVNode>();

                    // principal variation search: first try searching with a null window

                    const auto nullWinScore = -recurse(childPos, move, true, 0uz, extension).alpha_beta<false>();

                    if constexpr (PVNode) {
                        if (nullWinScore > bounds.alpha)
                            return -recurse(childPos, move, false, 0uz, extension).alpha_beta<true>();
                    }

                    return nullWinScore;
                }();

                ++stats.nodesSearched;

                if (interrupter.was_aborted())
                    return { };

                if (eval >= bounds.beta) {
                    // mate distance pruning can lower beta to the exact mate score, so
                    // a mating move found in a PV node causes a cutoff here, and must
                    // still be recorded in the PV
                    if constexpr (PVNode) {
                        pv.update(move, childPV);
                    }

                    transTable.store(
                        position, { .searchedDepth = depthLeft,
                                      .eval        = eval.to_tt(plyFromRoot),
                                      .evalType    = EvalType::Beta,
                                      .bestMove    = move });

                    ++stats.betaCutoffs;

                    if (position.is_quiet(move)) {
                        killerMoves.store(plyFromRoot, move);
                        update_history(move, quietsSearched);
                    }

                    // the captures searched before the cutoff are penalised even if a
                    // quiet move caused it
                    update_capture_history(move, capturesSearched);

                    update_correction_history(rawEval, eval, EvalType::Beta, move);

                    return eval;
                }

                if (position.is_quiet(move))
                    quietsSearched.emplace_back(move);
                else if (position.is_capture(move))
                    capturesSearched.emplace_back(move);

                if (not bestScore.has_value() or eval > *bestScore)
                    bestScore = eval;

                if (eval > bounds.alpha) {
                    bestMove     = move;
                    evalType     = EvalType::Exact;
                    bounds.alpha = eval;

                    if constexpr (PVNode) {
                        pv.update(move, childPV);
                    }
                }
            }

            // the first move is never pruned, so at least one move was searched
            assert(bestScore.has_value());

            auto score = bestScore.value_or(bounds.alpha);

            if constexpr (PVNode) {
                if (tbFloor.has_value() and score < *tbFloor) {
                    score    = *tbFloor;
                    evalType = EvalType::Beta;
                }

                if (tbCeiling.has_value() and score > *tbCeiling) {
                    score    = *tbCeiling;
                    evalType = EvalType::Alpha;
                }
            }

            transTable.store(
                position, { .searchedDepth = depthLeft,
                              .eval        = score.to_tt(plyFromRoot),
                              .evalType    = evalType,
                              .bestMove    = bestMove });

            update_correction_history(rawEval, score, evalType, bestMove);

            return score;
        }

    private:
        // the history bonus for a move that caused a cutoff at this depth
        [[nodiscard]] auto history_bonus() const noexcept -> int
        {
            // each update moves a score by up to about 10% of the table's maximum. A bonus of
            // depth * depth was so small next to the maximum that the scores barely moved
            static constexpr auto MAX_BONUS { 1600 };

            const auto depth = static_cast<int>(depthLeft) + 1;

            return std::min((16 * depth * depth) + (128 * (depth - 1)), MAX_BONUS);
        }

        // gives the move that caused a cutoff a history bonus, and the
        // quiet moves that were searched before it a penalty
        void update_history(const Move cutoffMove, const MoveList& quietsSearched)
        {
            const auto bonus = history_bonus();

            const bool whiteToMove = position.is_white_to_move();

            // the opponent's move that led to this node, & our own move before that. Either is
            // null after a null move (or before the root), & then its continuation isn't updated
            const auto prevMove    = ss->move;
            const auto ownPrevMove = std::prev(ss)->move;

            const auto update = [this, whiteToMove, prevMove, ownPrevMove](const Move move, const int amount) {
                history.update(whiteToMove, move, amount);
                continuationHistory.update(not whiteToMove, prevMove, whiteToMove, move, amount);
                continuationHistory.update(whiteToMove, ownPrevMove, whiteToMove, move, amount);
            };

            update(cutoffMove, bonus);

            for (const auto move : quietsSearched)
                update(move, -bonus);
        }

        // gives the move that caused a cutoff a capture history bonus if it's a capture,
        // and the captures that were searched before it a penalty
        void update_capture_history(const Move cutoffMove, const MoveList& capturesSearched)
        {
            const auto bonus = history_bonus();

            const bool whiteToMove = position.is_white_to_move();

            const auto update = [this, whiteToMove](const Move move, const int amount) {
                history.update_capture(whiteToMove, move, detail::captured_type(position, move), amount);
            };

            if (position.is_capture(cutoffMove))
                update(cutoffMove, bonus);

            for (const auto move : capturesSearched)
                update(move, -bonus);
        }

        // tries each capture that wins at least enough material to beat beta by PROBCUT_MARGIN,
        // first in a quiescence search & then, if that beats it too, in a search 4 plies shallower
        // than this node, both with a null window at the raised beta. Returns the score if one
        // beats it, & nothing if none do. Skipped if the TT already has a deep enough search
        // whose score is below the raised beta
        [[nodiscard]] auto probcut(const Score staticEval, const std::optional<TTData>& ttEntry) -> std::optional<Score>
        {
            const auto probBeta = static_cast<int>(bounds.beta.value) + PROBCUT_MARGIN;

            if (ttEntry.has_value() and ttEntry->searchedDepth + 3uz >= depthLeft
                and ttEntry->evalType != EvalType::Beta
                and std::cmp_less(Score::from_tt(ttEntry->eval, plyFromRoot).value, probBeta))
                return std::nullopt;

            // a copy of this node with a null window at the raised beta, so that recurse()
            // gives its children the right bounds
            auto node = *this;

            node.bounds = {
                .alpha = Score { static_cast<eval::Value>(probBeta - 1) },
                .beta  = Score { static_cast<eval::Value>(probBeta) }
            };

            auto captures = chess::moves::generate<true>(position);

            detail::order_moves_for_q_search(position, captures, history);

            const auto seeThreshold = probBeta - static_cast<int>(staticEval.value);

            for (const auto move : captures) {
                if (eval::see(position, move) < seeThreshold)
                    continue;

                const auto childPos = after_move(position, move);

                auto score = -node.recurse(childPos, move, true).quiescence<false>();

                if (std::cmp_greater_equal(score.value, probBeta))
                    score = -node.recurse(childPos, move, true, 3uz).alpha_beta<false>();

                if (interrupter.was_aborted())
                    return std::nullopt;

                if (std::cmp_greater_equal(score.value, probBeta) and not score.is_decisive()) {
                    transTable.store(
                        position, { .searchedDepth = depthLeft - 3uz,
                                      .eval        = score.to_tt(plyFromRoot),
                                      .evalType    = EvalType::Beta,
                                      .bestMove    = move });

                    return score;
                }
            }

            return std::nullopt;
        }

        // averages the difference between this node's score & its uncorrected static eval into
        // the correction history. This is skipped in check (no static eval), for mate & tablebase
        // scores, when the best move isn't quiet (the static eval doesn't see captures, so it
        // isn't wrong about the position for missing one), & when the score is a bound on the
        // wrong side of the static eval to say which way it's off
        void update_correction_history(
            const std::optional<Score> rawEval, const Score score, const EvalType evalType,
            const std::optional<Move> bestMove)
        {
            if (not rawEval.has_value() or score.is_decisive())
                return;

            if (bestMove.has_value() and not position.is_quiet(*bestMove))
                return;

            const auto staticEval = ss->staticEval.value();

            if (evalType == EvalType::Beta and score <= staticEval)
                return;

            if (evalType == EvalType::Alpha and score >= staticEval)
                return;

            correctionHistory.update(
                position.is_white_to_move(), position.pawnHash,
                static_cast<int>(score.value) - static_cast<int>(rawEval->value),
                static_cast<int>(depthLeft) + 1);
        }

        // returns the static eval to use for pruning: the TT's score instead, if it's from a search
        // of this position whose bound says the real score is on that side of the static eval.
        // Mate & tablebase scores aren't used, since a static eval can't stand in for those
        [[nodiscard]] auto refined_eval(const Score staticEval, const std::optional<TTData>& ttEntry) const -> Score
        {
            if (not ttEntry.has_value())
                return staticEval;

            const auto ttScore = Score::from_tt(ttEntry->eval, plyFromRoot);

            if (ttScore.is_decisive())
                return staticEval;

            switch (ttEntry->evalType) {
                case EvalType::Exact: return ttScore;
                case EvalType::Beta : return std::max(staticEval, ttScore);
                case EvalType::Alpha: return std::min(staticEval, ttScore);
                default             : return staticEval;
            }
        }

        // returns the number of plies by which to reduce the search of the given move
        template <bool PVNode>
        [[nodiscard]] auto get_reduction(
            const Move move, const Position& childPos, const size_t moveIdx, const bool inCheck,
            const std::span<const Move> killers) const -> size_t
        {
            static constexpr auto MIN_DEPTH { 3uz };

            // number of moves to search at full depth before reducing
            static constexpr auto FULL_DEPTH_MOVES { PVNode ? 3uz : 2uz };

            if (depthLeft < MIN_DEPTH or moveIdx < FULL_DEPTH_MOVES or inCheck
                or not position.is_quiet(move)
                or std::ranges::contains(killers, move)
                or childPos.is_check())
                return 0uz;

            // each this much combined history score changes the reduction by 1 ply, up to
            // MAX_HISTORY_ADJUSTMENT plies either way. Most quiets that are searched get history
            // penalties, so about half of the moves we reduce have a combined score of -8192 or
            // less, and without a limit they'd be reduced far more than the table says
            static constexpr auto HISTORY_DIVISOR { 8192 };
            static constexpr auto MAX_HISTORY_ADJUSTMENT { 2 };

            auto reduction = static_cast<int>(lmr_table_lookup(depthLeft, moveIdx));

            // reduce less in PV nodes
            if constexpr (PVNode) {
                if (reduction > 0)
                    --reduction;
            }

            // reduce more if our static eval isn't better than it was at our previous turn,
            // since the moves here are then less likely to raise alpha
            if (not is_improving(ss))
                ++reduction;

            // reduce moves with a good history less, and moves with a bad history more
            reduction -= std::clamp(
                history_score(move) / HISTORY_DIVISOR,
                -MAX_HISTORY_ADJUSTMENT, MAX_HISTORY_ADJUSTMENT);

            if (reduction <= 0)
                return 0uz;

            // never reduce straight into the quiescence search
            return std::min(static_cast<size_t>(reduction), depthLeft - 2uz);
        }

        // the main & continuation histories of a quiet move, summed the same way as in move ordering
        [[nodiscard]] auto history_score(const Move move) const -> int
        {
            const bool whiteToMove = position.is_white_to_move();

            return history.get(whiteToMove, move)
                 + continuationHistory.get(not whiteToMove, ss->move, whiteToMove, move)
                 + continuationHistory.get(whiteToMove, std::prev(ss)->move, whiteToMove, move);
        }

        // returns the most material the given capture can win: the captured piece, plus the
        // promotion gain for promotions. This uses the eval's own material weights (the larger
        // of the middlegame & endgame value), since the stand pat score is on the eval's scale
        [[nodiscard]] auto max_capture_gain(const Move move) const noexcept -> int
        {
            const auto value = [](const chess::pieces::Type type) {
                const auto weight = eval::DEFAULT_WEIGHTS.material(type);

                return std::max(weight.mg, weight.eg);
            };

            auto gain = value(chess::pieces::Type::Pawn); // en passant

            if (const auto captured = position.their_pieces().get_piece_on(move.to()))
                gain = value(*captured);

            if (const auto promoted = move.promoted_type())
                gain += value(*promoted) - value(chess::pieces::Type::Pawn);

            return gain;
        }

        // searches only captures, with no depth limit, to try to
        // improve the stability of the static evaluation function
        template <bool PVNode>
        [[nodiscard]] auto quiescence() -> Score
        {
            if (interrupter.should_abort(plyFromRoot) or position.is_draw())
                return { };

            stats.qDepth = std::max(stats.qDepth, plyFromRoot);

            if (const auto cutoff = bounds.mate_distance_pruning(plyFromRoot)) {
                ++stats.mdpCutoffs;
                return cutoff.value();
            }

            if (position.is_checkmate())
                return Score::mate(plyFromRoot);

            const bool inCheck = position.is_check();

            auto evaluation = corrected_eval(position, eval::evaluate(position, &pawnTable), correctionHistory);

            ++stats.staticEvals;

            if (not inCheck)
                ss->staticEval = evaluation;

            // see if we can get a cutoff (we may not need to generate moves for this position)
            if (evaluation >= bounds.beta) {
                ++stats.betaCutoffs;
                return evaluation;
            }

            // the stand pat score is a lower bound, since we can always choose not to capture
            auto bestScore = evaluation;

            bounds.alpha = std::max(bounds.alpha, evaluation);

            auto moves = chess::moves::generate<true>(position); // captures only

            detail::order_moves_for_q_search(position, moves, history);

            // delta pruning is turned off in the late endgame, where a capture can
            // be worth much more than the material it wins
            const bool deltaPruning = not inCheck and has_enough_non_pawn_material(position);

            const auto standPat = bestScore;

            for (const auto move : moves) {
                assert(position.is_capture(move));

                // delta pruning: skip captures that can't raise alpha even if they win the captured
                // piece for free. Not done when alpha is a mate or tablebase score (so we don't miss
                // a faster mate), or for captures that give check, since those can be mating captures.
                if (deltaPruning and not bounds.alpha.is_decisive()
                    and std::cmp_less(standPat.value + max_capture_gain(move) + DELTA_MARGIN, bounds.alpha.value)
                    and not after_move(position, move).is_check())
                    continue;

                // skip captures that lose material once all recaptures are played out
                if (not inCheck and eval::see(position, move) < 0)
                    continue;

                if constexpr (PVNode) {
                    childPV.reset();
                }

                evaluation = -(recurse(after_move(position, move), move).quiescence<PVNode>());

                ++stats.nodesSearched;

                if (interrupter.was_aborted())
                    return { };

                if (evaluation >= bounds.beta) {
                    // as in alpha_beta(), a mating capture may cause a cutoff
                    // here, and must still be recorded in the PV
                    if constexpr (PVNode) {
                        pv.update(move, childPV);
                    }

                    ++stats.betaCutoffs;
                    return evaluation;
                }

                bestScore = std::max(bestScore, evaluation);

                if (evaluation > bounds.alpha) {
                    bounds.alpha = evaluation;

                    if constexpr (PVNode) {
                        pv.update(move, childPV);
                    }
                }
            }

            return bestScore;
        }

        // move is the move that leads from this position to childPos
        [[nodiscard]] auto recurse(
            const Position& childPos, const Move move, const bool useNullWindow = false,
            const size_t reduction = 0uz, const size_t extension = 0uz)
            -> AlphaBetaContext
        {
            assert(reduction == 0uz or reduction + 1uz < depthLeft);

            const auto depth = depthLeft + extension;

            return { useNullWindow ? bounds.null_window() : bounds.invert(),
                childPos,
                depth > reduction ? depth - 1uz - reduction : 0uz,
                plyFromRoot + 1uz,
                transTable, interrupter, stats, childPV, killerMoves, history, continuationHistory, correctionHistory, pawnTable,
                tablebases, reset_child_stack_entry(move) };
        }

        // the reduction includes the 1 ply for the null move itself
        [[nodiscard]] auto recurse_null(const size_t reduction) -> AlphaBetaContext
        {
            AlphaBetaContext child {
                bounds.null_window_beta(),
                after_null_move(position),
                depthLeft > reduction ? depthLeft - reduction : 0uz,
                plyFromRoot + 1uz,
                transTable, interrupter, stats, childPV, killerMoves, history, continuationHistory, correctionHistory, pawnTable,
                tablebases, reset_child_stack_entry(Move { })
            };

            // don't allow 2 null moves in a row
            child.nullMoveAllowed = false;

            return child;
        }

        // resets the search stack entry for a child of this node, & returns it.
        // This is called each time a child is searched, so that the child doesn't
        // see anything left over from a node searched earlier at the same ply
        [[nodiscard]] auto reset_child_stack_entry(const Move move) const noexcept -> SearchStackEntry*
        {
            assert(plyFromRoot < MAX_PLY);

            auto* const child = std::next(ss);

            *child = { .move = move, .staticEval = std::nullopt };

            return child;
        }

        Bounds bounds;

        Position position;

        size_t depthLeft { 0uz }; // decreases each iteration, and when this reaches 0, we call the quiescence search

        size_t plyFromRoot { 0uz }; // increases each iteration

        bool nullMoveAllowed { true }; // false for the child of a null move

        TranspositionTable& transTable; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        Interrupter& interrupter; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        Stats& stats; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        KillerMoves& killerMoves; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        HistoryTable& history; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        ContinuationHistory& continuationHistory; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        CorrectionHistory& correctionHistory; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        PvList& pv; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        PawnTable& pawnTable; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        const TablebaseSettings& tablebases; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

        // this node's entry in the search stack. The entries for the previous
        // plies, including the sentinels before the root, are std::prev(ss, n)
        SearchStackEntry* ss;

        PvList childPV;
    };

    struct [[nodiscard]] RootSearchResult final {
        Position                  rootPosition;
        MoveList                  pv;
        Score                     bestScore;
        std::vector<Result::Line> otherLines; // only used in MultiPV mode
        Stats                     stats;
        milliseconds              duration { 0 };

        // the stats & duration are the totals for the whole search so far, not just this iteration
        [[nodiscard]] auto to_cb_result(
            const size_t depth, const size_t hashfull,
            const Stats& totalStats, const milliseconds totalDuration) const -> Result
        {
            return {
                .position               = rootPosition,
                .duration               = totalDuration,
                .depth                  = depth,
                .qDepth                 = totalStats.qDepth,
                .score                  = bestScore,
                .pv                     = pv,
                .otherLines             = otherLines,
                .nodesSearched          = totalStats.nodesSearched,
                .transpositionTableHits = totalStats.transTableHits,
                .betaCutoffs            = totalStats.betaCutoffs,
                .staticEvals            = totalStats.staticEvals,
                .mdpCutoffs             = totalStats.mdpCutoffs,
                .tbHits                 = totalStats.tbHits,
                .hashfull               = hashfull
            };
        }
    };

    // called when the first line's aspiration window fails low or high, with the line that the
    // failed search returned, which way it failed, & this iteration's stats so far
    using WindowFailReporter = std::function<void(const Result::Line&, Result::Bound, const Stats&)>;

    // appends the line that the transposition table expects from the given position, by following
    // the best moves stored for each position, until the line has maxLength moves. Each move is
    // checked to be legal, since a hash collision could give a move from another position
    void append_expected_line(
        MoveList&                 line,
        Position                  position,
        const TranspositionTable& transTable,
        const size_t              maxLength)
    {
        while (line.size() < maxLength) {
            const auto move = transTable.find(position).and_then(&TTData::bestMove);

            if (not move.has_value()
                or not std::ranges::contains(chess::moves::generate(position), *move))
                return;

            line.emplace_back(*move);
            position.make_move(*move);
        }
    }

    // reports each root move, except for the first moves of the lines that were found, followed
    // by the reply that refuted it. Each refutation is the line that the transposition table
    // expects after the root move, which starts with the move that caused the cutoff when the
    // root move was searched. Root moves with no known refutation aren't reported, which happens
    // when the reply was pruned before any move was searched (eg. after a move that loses a lot)
    void report_refutations(
        const RootSearchResult&   result,
        const MoveList&           rootMoves,
        const TranspositionTable& transTable,
        const size_t              depth,
        const Callbacks&          callbacks)
    {
        MoveList foundMoves;

        if (not result.pv.empty())
            foundMoves.emplace_back(result.pv.front());

        for (const auto& line : result.otherLines)
            if (not line.pv.empty())
                foundMoves.emplace_back(line.pv.front());

        // the root move itself is 1 ply of the iteration's depth
        const auto maxLength = std::max(depth - 1uz, 1uz);

        for (const auto move : rootMoves) {
            if (std::ranges::contains(foundMoves, move))
                continue;

            MoveList refutation;

            append_expected_line(
                refutation, after_move(result.rootPosition, move), transTable, maxLength);

            if (not refutation.empty())
                callbacks.refutation(move, refutation);
        }
    }

    // searches all the root moves, except for the excluded moves, to find the best line.
    // Like the rest of the search, this is fail-soft: if the search fails low, the returned PV
    // is empty & the score is the best of the root moves' scores (an upper bound), & if it fails
    // high, the PV starts with the move that failed high & the score is its score (a lower bound)
    [[nodiscard]] auto search_root_line(
        const size_t        depth,
        const Options&      options,
        const MoveList&     excludedMoves,
        const Position&     position,
        TranspositionTable& transTable,
        Interrupter&        interrupter,
        Worker&             worker,
        SearchStack&        stack,
        const Callbacks&    callbacks,
        Stats&              stats,
        const Bounds        initialBounds = { })
        -> Result::Line
    {
        Bounds   bounds { initialBounds };
        MoveList pv;

        // the best score of any root move searched so far, which may be below alpha
        std::optional<Score> bestScore;

        const auto tablebases = TablebaseSettings::from(options);

        const auto lineStartNodes = stats.nodesSearched;

        // in MultiPV mode, only the first line counts for the time management
        if (excludedMoves.empty())
            stats.bestMoveNodes = 0uz;

        auto moveIdx = 0uz;

        for (const auto move : options.movesToSearch) {
            if (std::ranges::find(excludedMoves, move) != excludedMoves.end())
                continue;

            // with an aspiration window, the first move may fail low without raising alpha,
            // but the later moves should still get a null window search first
            const bool isFirstMove = moveIdx == 0uz;

            callbacks.root_move(move, moveIdx++);

            // the line is only built when it'll be printed, so this costs nothing otherwise.
            // Helper threads have no callbacks, so only the main thread reports its line
            if (options.showCurrLine and callbacks.onCurrLine != nullptr) {
                MoveList currLine;
                currLine.emplace_back(move);

                append_expected_line(
                    currLine, after_move(position, move), transTable, depth);

                callbacks.curr_line(currLine);
            }

            const auto nodesBefore = stats.nodesSearched;

            PvList childPV;

            auto create_context = [depth, move, &transTable, &interrupter, &stats, &childPV, &worker, &stack, &tablebases](const Bounds boundsToUse, const Position& pos) {
                // reset each time, as in AlphaBetaContext::recurse()
                auto* const stackEntry = stack.at(1uz);

                *stackEntry = { .move = move, .staticEval = std::nullopt };

                return AlphaBetaContext {
                    boundsToUse, pos, depth, 1uz, transTable, interrupter, stats, childPV, worker.killerMoves, *worker.history, *worker.continuationHistory, *worker.correctionHistory, worker.pawnTable, tablebases, stackEntry
                };
            };

            // principal variation search: first try searching with a null window
            const auto score = [bounds, &position, move, isFirstMove, make_context = std::move(create_context)] {
                const auto newPos = after_move(position, move);

                if (isFirstMove) {
                    return -make_context(bounds.invert(), newPos)
                                .alpha_beta<true>();
                }

                const auto nullWinScore = -make_context(bounds.null_window(), newPos)
                                               .alpha_beta<false>();

                if (bounds.contains(nullWinScore)) {
                    return -make_context(bounds.invert(), newPos)
                                .alpha_beta<true>();
                }

                return nullWinScore;
            }();

            ++stats.nodesSearched;

            // an aborted search's score is meaningless, so it mustn't make this the best move
            if (interrupter.was_aborted())
                break;

            if (not bestScore.has_value() or score > *bestScore)
                bestScore = score;

            if (score > bounds.alpha) {
                bounds.alpha = score;

                pv.clear();
                pv.emplace_back(move);

                // in MultiPV mode, only the first line's best move counts
                if (excludedMoves.empty())
                    stats.bestMoveNodes = stats.nodesSearched - nodesBefore;

                childPV.to_movelist(pv);

                worker.killerMoves.store(0uz, move);
            }

            // fail high (only possible with an aspiration window)
            if (bounds.alpha >= bounds.beta)
                break;
        }

        if (excludedMoves.empty())
            stats.firstLineNodes = stats.nodesSearched - lineStartNodes;

        return {
            .score = pv.empty() ? bestScore.value_or(bounds.alpha) : bounds.alpha,
            .pv    = pv
        };
    }

    // aspiration windows: searches the first line with a narrow window around the average score
    // of the previous iterations, & widens the window on the side that failed until the score is
    // inside it. Each fail high searches 1 ply less, since we already know the score is at
    // least as good as we expected, until a fail low resets the depth
    [[nodiscard]] auto search_root_line_aspiration(
        const size_t               depth,
        Options&                   options,
        const Position&            position,
        TranspositionTable&        transTable,
        Interrupter&               interrupter,
        Worker&                    worker,
        SearchStack&               stack,
        const Callbacks&           callbacks,
        Stats&                     stats,
        const std::optional<Score> avgScore,
        const WindowFailReporter&  reportWindowFail)
        -> Result::Line
    {
        const MoveList excludedMoves;

        // don't use a window if there's no score to center it on, or if it's a mate, a tablebase
        // result, or so big that the window would be opened all the way anyway
        if (not avgScore.has_value() or avgScore->is_decisive()
            or std::abs(static_cast<int>(avgScore->value)) >= ASPIRATION_MAX_SCORE) {
            return search_root_line(
                depth, options, excludedMoves, position, transTable, interrupter, worker, stack, callbacks, stats);
        }

        static constexpr int maxValue = eval::MAX;

        const int center = avgScore->value;

        auto delta = aspiration_delta(center);

        auto alpha = center - delta;
        auto beta  = center + delta;

        auto failHighReduction = 0uz;

        while (true) {
            const Bounds bounds {
                .alpha = Score { static_cast<eval::Value>(alpha) },
                .beta  = Score { static_cast<eval::Value>(beta) }
            };

            auto line = search_root_line(
                depth - failHighReduction, options, excludedMoves, position, transTable, interrupter,
                worker, stack, callbacks, stats, bounds);

            // root_search() decides what to keep from an aborted search
            if (interrupter.was_aborted())
                return line;

            const int score = line.score.value;

            if (line.pv.empty() or line.score <= bounds.alpha) {
                // fail low: beta moves to the middle of the old window, & alpha goes below
                // the score that the search found
                beta  = (alpha + beta) / 2;
                alpha = score - delta;

                failHighReduction = 0uz;

                if (reportWindowFail != nullptr)
                    reportWindowFail(line, Result::Bound::Upper, stats);
            } else if (line.score >= bounds.beta) {
                // fail high: beta goes above the score that the search found, & the move that
                // failed high is searched first in the re-search
                beta = score + delta;

                if (reportWindowFail != nullptr)
                    reportWindowFail(line, Result::Bound::Lower, stats);

                if (not line.score.is_decisive()) {
                    failHighReduction = std::min({ failHighReduction + 1uz,
                        ASPIRATION_MAX_FAIL_HIGH_REDUCTION,
                        depth - 1uz });
                }

                if (const auto it = std::ranges::find(options.movesToSearch, line.pv.front());
                    it != options.movesToSearch.end()) {
                    std::rotate(options.movesToSearch.begin(), it, std::next(it));
                }
            } else {
                return line;
            }

            // this also opens the window all the way if the search found a mate score
            if (alpha <= -ASPIRATION_MAX_SCORE)
                alpha = -maxValue;

            if (beta >= ASPIRATION_MAX_SCORE)
                beta = maxValue;

            delta += delta / 2;
        }
    }

    [[nodiscard]] auto root_search(
        const size_t               depth,
        Options&                   options,
        const Position&            position,
        TranspositionTable&        transTable,
        Interrupter&               interrupter,
        Worker&                    worker,
        SearchStack&               stack,
        const Callbacks&           callbacks,
        const std::optional<Move>  prevBestMove,
        const std::optional<Score> windowCenter,
        const WindowFailReporter&  reportWindowFail = { })
        -> RootSearchResult
    {
        const Timer timer;

        worker.killerMoves.clear();

        // the root has no previous moves, so this doesn't use the continuation history
        detail::order_moves_for_search(
            position, options.movesToSearch, transTable,
            transTable.find(position).and_then(&TTData::bestMove), worker.killerMoves.get(0uz), *worker.history,
            *worker.continuationHistory, Move { }, Move { });

        // the root position is never stored in the transposition table, so the move ordering
        // can't know about the previous iteration's best move. Search it first explicitly
        if (prevBestMove.has_value()) {
            if (const auto it = std::ranges::find(options.movesToSearch, *prevBestMove);
                it != options.movesToSearch.end()) {
                std::rotate(options.movesToSearch.begin(), it, std::next(it));
            }
        }

        RootSearchResult result;

        result.rootPosition = position;

        // in MultiPV mode, we search the root moves once for each line, each time
        // excluding the first moves of the lines that have already been found
        const auto numLines = std::clamp(options.multiPV, 1uz, options.movesToSearch.size());

        MoveList excludedMoves;

        for (auto lineIdx = 0uz; lineIdx < numLines; ++lineIdx) {
            auto line = lineIdx == 0uz
                          ? search_root_line_aspiration(
                                depth, options, position, transTable, interrupter, worker, stack, callbacks, result.stats, windowCenter,
                                reportWindowFail)
                          : search_root_line(
                                depth, options, excludedMoves, position, transTable, interrupter, worker, stack, callbacks, result.stats);

            // if the search was aborted, the first line's best move so far was still fully searched,
            // so it's kept (see Context::search()). With an aspiration window, that's only from
            // the search that was aborted, since a search that failed returns an empty PV or a
            // move that failed high, & either way it's searched again
            if (interrupter.was_aborted()) {
                if (lineIdx == 0uz and not line.pv.empty()) {
                    result.pv        = std::move(line.pv);
                    result.bestScore = line.score;
                }

                break;
            }

            if (line.pv.empty())
                break;

            excludedMoves.emplace_back(line.pv.front());

            if (lineIdx == 0uz) {
                result.pv        = std::move(line.pv);
                result.bestScore = line.score;
            } else {
                result.otherLines.emplace_back(std::move(line));
            }
        }

        result.duration = timer.get_duration();

        return result;
    }

    // the iteration depth from which the soft time limit is scaled by how the search is going.
    // Below this, the iterations are too short for their statistics to mean much
    constexpr auto TM_SCALING_MIN_DEPTH { 7uz };

    // the most consecutive iterations that the best move or score staying the same counts for
    constexpr auto MAX_STABILITY { 4uz };

    // indexed by the number of consecutive iterations that had the same best move
    constexpr std::array<double, MAX_STABILITY + 1uz> BEST_MOVE_STABILITY_SCALES {
        2.43, 1.35, 1.09, 0.88, 0.68
    };

    // indexed by the number of consecutive iterations whose score was within
    // EVAL_STABILITY_MARGIN of the one before
    constexpr std::array<double, MAX_STABILITY + 1uz> EVAL_STABILITY_SCALES {
        1.25, 1.15, 1.00, 0.94, 0.88
    };

    constexpr auto EVAL_STABILITY_MARGIN { 10 };

    // how many iterations in a row the best move & score have stayed the same
    struct Stability final {
        size_t bestMove { 0uz };
        size_t eval { 0uz };

        std::optional<Score> prevScore;

        void update(const std::optional<Move> prevBestMove, const RootSearchResult& result) noexcept
        {
            if (prevBestMove.has_value() and not result.pv.empty() and result.pv.front() == *prevBestMove)
                bestMove = std::min(bestMove + 1uz, MAX_STABILITY);
            else
                bestMove = 0uz;

            if (prevScore.has_value()
                and std::abs(static_cast<int>(result.bestScore) - static_cast<int>(*prevScore)) <= EVAL_STABILITY_MARGIN)
                eval = std::min(eval + 1uz, MAX_STABILITY);
            else
                eval = 0uz;

            prevScore = result.bestScore;
        }
    };

    // When most of the nodes went into searching the best move, the other moves were refuted
    // quickly, so the best move probably won't change & we can stop sooner. When the best move
    // took only a small share of the nodes, the other moves were hard to refute, so it's worth
    // searching longer. The node scale goes from 0.675 (all the nodes) to 2.025 (none of them).
    // We also stop sooner when the best move & score have stayed the same for a few iterations,
    // & search longer when they've just changed
    [[nodiscard]] auto scale_soft_time_limit(
        const milliseconds softLimit, const size_t depth, const Stats& stats, const Stability& stability) noexcept -> milliseconds
    {
        if (depth < TM_SCALING_MIN_DEPTH or stats.firstLineNodes == 0uz)
            return softLimit;

        const auto bestMoveFraction = static_cast<double>(stats.bestMoveNodes)
                                    / static_cast<double>(stats.firstLineNodes);

        const auto scale = (1.5 - bestMoveFraction) * 1.35
                         * BEST_MOVE_STABILITY_SCALES.at(stability.bestMove)
                         * EVAL_STABILITY_SCALES.at(stability.eval);

        return milliseconds {
            static_cast<milliseconds::rep>(static_cast<double>(softLimit.count()) * scale)
        };
    }

    using std::memory_order;

    struct ActiveFlagSetter final {
        explicit ActiveFlagSetter(std::atomic_bool& flag)
            : value { flag }
        {
            value.store(true, memory_order::relaxed);
        }

        // release, so that whoever sees the flag cleared also sees everything the search wrote,
        // including whatever the search complete callback stored
        ~ActiveFlagSetter() { value.store(false, memory_order::release); }

        ActiveFlagSetter(const ActiveFlagSetter&)            = delete;
        ActiveFlagSetter& operator=(const ActiveFlagSetter&) = delete;
        ActiveFlagSetter(ActiveFlagSetter&&)                 = delete;
        ActiveFlagSetter& operator=(ActiveFlagSetter&&)      = delete;

    private:
        std::atomic_bool& value; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
    };

    // the aspiration window is centered on the average of the iterations' scores, weighted
    // towards the latest ones, which swings less than the latest score on its own. A mate
    // score resets it, since it doesn't average with anything
    [[nodiscard]] auto update_average_score(
        const std::optional<Score> avgScore, const Score latestScore) -> Score
    {
        if (avgScore.has_value() and not avgScore->is_decisive() and not latestScore.is_decisive()) {
            return Score { static_cast<eval::Value>(
                (static_cast<int>(avgScore->value) + static_cast<int>(latestScore.value)) / 2) };
        }

        return latestScore;
    }

    // a helper thread's search. It searches the same position as the main thread, & only shares
    // what it finds through the transposition table. It ignores the time & depth limits, &
    // keeps going deeper until the main thread sets the stop flag
    void helper_search(
        const Position&      position,
        Options&             options,
        TranspositionTable&  transTable,
        std::atomic_bool&    stopFlag,
        Worker&              worker,
        std::atomic<size_t>& nodesSearched)
    {
        // helpers never ponder, & aren't limited by time
        const std::atomic_bool notPondering { false };

        Interrupter interrupter { stopFlag, notPondering, std::nullopt, true };

        worker.history->age();

        SearchStack stack;

        if (not position.is_check())
            stack.at(0uz)->staticEval = corrected_eval(
                position, eval::evaluate(position, &worker.pawnTable), *worker.correctionHistory);

        // helpers don't print anything
        const Callbacks noCallbacks;

        std::optional<Move>  prevBestMove;
        std::optional<Score> avgScore;

        auto completedDepth { 0uz };
        auto totalNodes { 0uz };

        for (auto depth = 1uz; depth <= MAX_DEPTH; ++depth) {
            if (interrupter.should_abort(0uz))
                break;

            const auto windowCenter = completedDepth >= ASPIRATION_MIN_DEPTH
                                        ? avgScore
                                        : std::nullopt;

            const auto res = root_search(
                depth, options, position, transTable, interrupter, worker, stack, noCallbacks, prevBestMove, windowCenter);

            totalNodes += res.stats.nodesSearched;

            // only this thread writes it, & the main thread only reads it for the info output
            nodesSearched.store(totalNodes, memory_order::relaxed);

            if (interrupter.was_aborted())
                break;

            completedDepth = depth;

            if (not res.pv.empty())
                prevBestMove = res.pv.front();

            avgScore = update_average_score(avgScore, res.bestScore);

            interrupter.iteration_completed();
        }
    }

} // namespace

// a helper thread for Lazy SMP. It sleeps until the main thread starts a search, then runs
// helper_search() with its own worker until the main thread stops it
struct Context::Helper final {
    explicit Helper(Context& ctx)
        : context { ctx }
    {
    }

    ~Helper()
    {
        threadShouldExit.store(true, memory_order::release);

        // wake the thread up, since it's waiting for a search to start
        startSearch.store(true, memory_order::release);
        startSearch.notify_one();

        thread.join();
    }

    Helper(const Helper&)            = delete;
    Helper& operator=(const Helper&) = delete;
    Helper(Helper&&)                 = delete;
    Helper& operator=(Helper&&)      = delete;

    // the options are copied, since the main thread reorders its root moves as it searches
    void start(const Options& mainOptions)
    {
        options         = mainOptions;
        options.multiPV = 1uz;

        nodesSearched.store(0uz, memory_order::relaxed);
        finished.store(false, memory_order::relaxed);

        startSearch.store(true, memory_order::release);
        startSearch.notify_one();
    }

    // blocks until the helper's search has returned, after the context's helpersStop flag is set
    void wait() const { finished.wait(false, memory_order::acquire); }

    [[nodiscard]] auto nodes_searched() const noexcept -> size_t
    {
        return nodesSearched.load(memory_order::relaxed);
    }

    Worker worker;

private:
    void thread_func()
    {
        while (true) {
            startSearch.wait(false, memory_order::acquire);

            if (threadShouldExit.load(memory_order::acquire))
                return;

            startSearch.store(false, memory_order::relaxed);

            helper_search(context.position, options, context.transTable,
                context.helpersStop, worker, nodesSearched);

            finished.store(true, memory_order::release);
            finished.notify_all();
        }
    }

    Context& context; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

    Options options;

    alignas(util::memory::CacheLineSize) std::atomic<size_t> nodesSearched { 0uz };

    alignas(util::memory::CacheLineSize) std::atomic_bool threadShouldExit { false };
    alignas(util::memory::CacheLineSize) std::atomic_bool startSearch { false };
    alignas(util::memory::CacheLineSize) std::atomic_bool finished { true };

    // declared last, since the thread starts running as soon as it's created
    util::LargeStackThread thread { THREAD_STACK_SIZE, [this] { thread_func(); } };
};

Context::Context() = default;

Context::Context(Callbacks&& callbacksToUse)
    : callbacks { std::move(callbacksToUse) }
{
}

Context::~Context() = default;

void Context::clear_transposition_table()
{
    // this, so that it isn't mistaken for std::abort()
    this->abort();
    wait();

    transTable.clear();
    mainWorker->pawnTable.clear();

    for (const auto& helper : helpers)
        helper->worker.pawnTable.clear();
}

void Context::clear_history()
{
    this->abort();
    wait();

    mainWorker->clear_history();

    for (const auto& helper : helpers)
        helper->worker.clear_history();
}

auto Context::filter_root_moves_with_tablebases() -> size_t
{
    // with MultiPV, the lines that lose or draw are wanted too
    if (options.multiPV != 1uz)
        return 0uz;

    const auto cardinality = std::min(options.syzygyProbeLimit, syzygy::largest());

    if (position.whitePieces.occupied.count() + position.blackPieces.occupied.count() > cardinality)
        return 0uz;

    const auto ranking = syzygy::rank_root_moves(position, options.syzygy50MoveRule);

    if (not ranking.has_value())
        return 0uz;

    const auto rank_of = [&ranking](const Move move) {
        const auto found = std::ranges::find(ranking->moves, move, &syzygy::RankedMove::move);

        assert(found != ranking->moves.end());

        return found->rank;
    };

    // searchmoves may have left out the best moves, so this is the best of the ones we were asked to search
    const auto bestRank = std::ranges::max(options.movesToSearch | std::views::transform(rank_of));

    const auto worse = std::ranges::remove_if(options.movesToSearch, [&rank_of, bestRank](const Move move) {
        return rank_of(move) < bestRank;
    });

    options.movesToSearch.erase(worse.begin(), worse.end());

    // the DTZ ranking already keeps the result, & makes progress towards it, so probing the
    // WDL tables in the search would only add work. Without DTZ, the WDL probes still help a
    // winning side find the way to win, as in Stockfish
    if (ranking->usedDTZ or bestRank <= 0)
        options.syzygyProbeLimit = 0uz;

    return ranking->moves.size();
}

auto Context::load_tablebases(const std::string_view path) -> size_t
{
    // the helpers have always stopped by the time the main search returns
    this->abort();
    wait();

    return syzygy::init(path);
}

void Context::set_num_threads(const size_t numThreads)
{
    assert(numThreads > 0uz);

    this->abort();
    wait();

    const auto numHelpers = numThreads - 1uz;

    // the helpers that are kept keep their history tables
    if (helpers.size() > numHelpers) {
        helpers.resize(numHelpers);
        return;
    }

    helpers.reserve(numHelpers);

    while (helpers.size() < numHelpers)
        helpers.emplace_back(std::make_unique<Helper>(*this));
}

void Context::stop_helpers()
{
    helpersStop.store(true, memory_order::release);

    for (const auto& helper : helpers)
        helper->wait();
}

auto Context::helper_nodes_searched() const noexcept -> size_t
{
    return std::ranges::fold_left(helpers, 0uz, [](const size_t total, const auto& helper) {
        return total + helper->nodes_searched();
    });
}

void Context::search() // NOLINT(readability-function-cognitive-complexity)
{
    assert(options.depth > 0uz);

    // sets activeFlag to true while inside this function (Thread::start() may already have set
    // it), resets it to false once function exits
    const ActiveFlagSetter activeFlagRAII { activeFlag };

    Interrupter interrupter { exitFlag, pondering, options.searchTime, options.infinite };

    transTable.new_search();
    mainWorker->history->age();

    // the continuation history isn't aged: it has far more entries than the main history, so
    // each one gets few updates in a search, & halving it every move would throw most of that away

    // the sentinels before the root are never written to, so they keep the null moves & missing
    // static evals that they start with. The root's entry keeps its null move (the game's real
    // previous moves aren't known here, since Position doesn't store them), but gets the root's
    // static eval, so that nodes 2 plies from the root can compare with it.
    SearchStack stack;

    if (not position.is_check())
        stack.at(0uz)->staticEval = corrected_eval(
            position, eval::evaluate(position, &mainWorker->pawnTable), *mainWorker->correctionHistory);

    callbacks.search_start(options);

    // if the movesToSearch was empty, then we search all legal moves
    if (options.movesToSearch.empty()) {
        chess::moves::generate(position, std::back_inserter(options.movesToSearch));

        // we shouldn't have been given a checkmated position to search
        assert(not options.movesToSearch.empty());
    }

    // this can't just check movesToSearch, because searchmoves may have restricted the search to 1
    // move out of many, & then we still want to search it as deep as we were asked to
    const bool onlyOneLegalMove = chess::moves::generate(position).size() == 1uz;

    const auto rootTbHits = filter_root_moves_with_tablebases();

    // the helpers start after the root moves are generated, so that they search the same ones
    helpersStop.store(false, memory_order::release);

    for (const auto& helper : helpers)
        helper->start(options);

    RootSearchResult result;

    // the counts over every iteration, including one that was aborted, which are what's reported
    Stats totalStats;

    totalStats.tbHits = rootTbHits;

    // the nodes that are reported include the helpers' ones. The other counts are only this thread's
    const auto reported_stats = [this, &totalStats] {
        auto stats = totalStats;
        stats.nodesSearched += helper_nodes_searched();
        return stats;
    };

    // iterative deepening
    auto depth { 1uz };

    // the last depth that was fully searched, which is the depth we report
    auto completedDepth { 0uz };

    // the deepest iteration we'll search. Without this limit, when we're being mated each
    // iteration only searches a handful of nodes, so we'd keep going far past MAX_PLY
    const auto maxDepth = std::min(options.depth, MAX_DEPTH);

    Stability stability;

    std::optional<Score> avgScore;

    while ((options.infinite or pondering.load(memory_order::acquire) or depth <= maxDepth)
           and depth <= MAX_DEPTH) {
        if (interrupter.should_abort(0uz))
            break;

        const auto prevBestMove = result.pv.empty()
                                    ? std::nullopt
                                    : std::optional { result.pv.front() };

        const auto windowCenter = completedDepth >= ASPIRATION_MIN_DEPTH
                                    ? avgScore
                                    : std::nullopt;

        // after the search has been running for a while, aspiration window fails are reported as
        // bounds, so that a GUI isn't left showing a stale score through several re-searches
        const auto reportWindowFail = [this, &interrupter, &reported_stats, depth](
                                          const Result::Line& line, const Result::Bound bound, const Stats& iterationStats) {
            const auto duration = interrupter.get_search_duration();

            if (duration < options.windowFailReportDelay)
                return;

            auto stats = reported_stats();
            stats.add(iterationStats);

            const RootSearchResult failed {
                .rootPosition = position,
                .pv           = line.pv,
                .bestScore    = line.score,
                .otherLines   = { },
                .stats        = { },
                .duration     = duration
            };

            auto result  = failed.to_cb_result(depth, transTable.hashfull(), stats, duration);
            result.bound = bound;

            callbacks.window_fail(result);
        };

        const auto res = root_search(
            depth, options, position, transTable, interrupter, *mainWorker, stack, callbacks, prevBestMove, windowCenter,
            reportWindowFail);

        totalStats.add(res.stats);

        if (interrupter.was_aborted()) {
            // The previous best move is searched first, so any move that the aborted iteration
            // found was fully searched to this depth & either is that move or beat it. With
            // MultiPV, the other lines would be lost, so the last complete iteration is kept.
            // The reported depth is still the last one that was completed
            if (not res.pv.empty() and options.multiPV == 1uz)
                result = res;

            break;
        }

        result         = res;
        completedDepth = depth;

        stability.update(prevBestMove, result);

        avgScore = update_average_score(avgScore, result.bestScore);

        interrupter.iteration_completed();

        if (options.showRefutations and callbacks.onRefutation != nullptr)
            report_refutations(result, options.movesToSearch, transTable, depth, callbacks);

        // check if we should abort the search
        if (not(options.infinite or pondering.load(memory_order::acquire))) {
            // check "mate in X" search bound
            if (options.mateIn.has_value() and result.bestScore.is_mate()) {
                if (const auto targetPliesToMate = *options.mateIn * 2uz;
                    result.bestScore.ply_to_mate() <= targetPliesToMate)
                    break;
            }

            // if we've found a forced mate within the search depth, a deeper
            // iteration can't find a shorter one, so don't keep searching
            if (result.bestScore.is_winning_mate()
                and result.bestScore.ply_to_mate() <= depth)
                break;

            // only 1 legal move, don't do a deeper iteration
            if (onlyOneLegalMove)
                break;

            // if we've hit our node limit, don't do a deeper iteration
            if (totalStats.nodesSearched + helper_nodes_searched() >= options.maxNodes)
                break;

            // once we've used up the soft time limit, don't start a deeper iteration
            if (options.softSearchTime.has_value()
                and interrupter.get_search_duration() >= scale_soft_time_limit(*options.softSearchTime, depth, result.stats, stability))
                break;

            // if the iteration we just completed took as much or more time than we
            // have remaining for the search, then don't start a deeper iteration
            // because it would probably get interrupted
            if (const auto remaining = interrupter.get_remaining_time()) {
                if (result.duration >= *remaining)
                    break;
            }
        }

        // without this check, the final info output would be printed twice
        // in the infinite case, we do allow this repetition because we want to print the
        // final output before we're going to spin, then the stop command will print the
        // final info again and the bestmove
        if (depth < maxDepth or options.infinite or pondering.load(memory_order::acquire)) {
            callbacks.iteration_complete(
                result.to_cb_result(depth, transTable.hashfull(), reported_stats(), interrupter.get_search_duration()));
        }

        ++depth;
    } // iterative deepening loop end

    // when in ponder mode, we don't want to exit the search
    // until we've received either a stop or ponderhit command
    if (pondering.load(memory_order::acquire)) {
        util::progressive_backoff([this]() noexcept {
            return exitFlag.load(memory_order::acquire)
                or not pondering.load(memory_order::acquire);
        });
    } else if (options.infinite) {
        util::progressive_backoff([this]() noexcept {
            return exitFlag.load(memory_order::acquire);
        });
    }

    // the helpers must have stopped before the best move is reported, since otherwise they'd
    // still be writing to the transposition table when the next search starts
    stop_helpers();

    callbacks.search_complete(
        result.to_cb_result(completedDepth, transTable.hashfull(), reported_stats(), interrupter.get_search_duration()));
}

void Context::wait() const
{
    util::progressive_backoff([this]() noexcept {
        return not activeFlag.load(memory_order::acquire);
    });
}

} // namespace ben_bot::search
