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
#include <libbenbot/eval/Score.hpp>

inline constexpr auto TAGS { "[eval][Score]" };

using ben_bot::eval::Score;

TEST_CASE("Score - is_mate()", TAGS)
{
    REQUIRE_FALSE(Score { }.is_mate());

    static constexpr auto mate = Score::mate(0uz);

    REQUIRE(mate.is_mate());
    REQUIRE((-mate).is_mate());
}

TEST_CASE("Score - is_winning_mate()/is_losing_mate()", TAGS)
{
    static constexpr auto mate = Score::mate(1uz);

    REQUIRE(mate.is_mate());
    STATIC_REQUIRE(mate.is_losing_mate());

    static constexpr auto flipped = -mate;

    REQUIRE(flipped.is_mate());
    STATIC_REQUIRE(flipped.is_winning_mate());
}

TEST_CASE("Score - ply_to_mate()", TAGS)
{
    for (auto ply = 0uz; ply <= 500uz; ++ply) {
        const auto mate = Score::mate(ply);

        REQUIRE(mate.is_mate());
        REQUIRE(mate.ply_to_mate() == ply);

        const auto flipped = -mate;

        REQUIRE(flipped.is_mate());
        REQUIRE(flipped.ply_to_mate() == ply);
    }
}

TEST_CASE("Score - to/from TT", TAGS)
{
    for (auto matePly = 0uz; matePly <= 500uz; ++matePly) {
        const auto mate = Score::mate(matePly);

        for (auto storePly = 0uz; storePly <= matePly; ++storePly) {
            const auto distance = matePly - storePly;

            {
                const auto ttVal = mate.to_tt(storePly);

                // stored value is relative to the stored node
                REQUIRE(ttVal == Score::mate(distance));

                REQUIRE(Score::from_tt(ttVal, storePly) == mate);

                // probing at a different ply preserves the distance to mate
                for (auto probePly = 0uz; probePly <= 10uz; ++probePly) {
                    const auto probed = Score::from_tt(ttVal, probePly);

                    REQUIRE(probed.is_losing_mate());
                    REQUIRE(probed.ply_to_mate() == probePly + distance);
                }
            }
            {
                const auto flipped = -mate;

                const auto ttVal = flipped.to_tt(storePly);

                REQUIRE(ttVal == -Score::mate(distance));

                REQUIRE(Score::from_tt(ttVal, storePly) == flipped);

                for (auto probePly = 0uz; probePly <= 10uz; ++probePly) {
                    const auto probed = Score::from_tt(ttVal, probePly);

                    REQUIRE(probed.is_winning_mate());
                    REQUIRE(probed.ply_to_mate() == probePly + distance);
                }
            }
        }
    }
}

TEST_CASE("Score - to/from TT (non-mate)", TAGS)
{
    for (const auto value : { -500, -1, 0, 1, 500 }) {
        const Score score { static_cast<ben_bot::eval::Value>(value) };

        for (auto ply = 0uz; ply <= 10uz; ++ply) {
            REQUIRE(score.to_tt(ply) == score.value);
            REQUIRE(Score::from_tt(score.to_tt(ply), ply) == score);
        }
    }
}

TEST_CASE("Score - tablebase scores", TAGS)
{
    namespace eval = ben_bot::eval;

    static constexpr auto win  = Score::tb_win(5uz);
    static constexpr auto loss = Score::tb_loss(5uz);

    STATIC_REQUIRE(win.value == eval::TB_WIN - 5);
    STATIC_REQUIRE(loss == -win);

    STATIC_REQUIRE(win.is_tb_win());
    STATIC_REQUIRE_FALSE(win.is_tb_loss());
    STATIC_REQUIRE(loss.is_tb_loss());
    STATIC_REQUIRE_FALSE(loss.is_tb_win());

    // a tablebase win is never a mate, & always scores below one
    REQUIRE_FALSE(win.is_mate());
    REQUIRE_FALSE(loss.is_mate());
    STATIC_REQUIRE(win < -Score::mate(eval::MAX_TB_PLY));
    STATIC_REQUIRE(loss > Score::mate(eval::MAX_TB_PLY));

    // the further from the root, the lower the score
    STATIC_REQUIRE(Score::tb_win(10uz) < win);

    STATIC_REQUIRE(Score::tb_win(eval::MAX_TB_PLY).value == eval::TB_WIN_IN_MAX_PLY);
    STATIC_REQUIRE(Score::tb_win(eval::MAX_TB_PLY).is_tb_win());
}

TEST_CASE("Score - is_decisive()", TAGS)
{
    namespace eval = ben_bot::eval;

    STATIC_REQUIRE_FALSE(Score { }.is_decisive());
    STATIC_REQUIRE_FALSE(Score { eval::TB_WIN_IN_MAX_PLY - 1 }.is_decisive());
    STATIC_REQUIRE_FALSE(Score { -(eval::TB_WIN_IN_MAX_PLY - 1) }.is_decisive());

    STATIC_REQUIRE(Score::tb_win(3uz).is_decisive_win());
    STATIC_REQUIRE(Score::tb_loss(3uz).is_decisive_loss());

    static constexpr auto mated = Score::mate(3uz);

    STATIC_REQUIRE(mated.is_decisive_loss());
    STATIC_REQUIRE((-mated).is_decisive_win());

    STATIC_REQUIRE(Score::tb_win(3uz).is_decisive());
    STATIC_REQUIRE(mated.is_decisive());
    STATIC_REQUIRE_FALSE(mated.is_tb_loss());
}

TEST_CASE("Score - to/from TT (tablebase)", TAGS)
{
    for (auto rootPly = 0uz; rootPly < 100uz; rootPly += 7uz) {
        for (auto nodePly = 0uz; nodePly <= rootPly; nodePly += 3uz) {
            const auto win = Score::tb_win(rootPly);

            // stored at nodePly, & probed at the same ply, the score is unchanged
            REQUIRE(Score::from_tt(win.to_tt(nodePly), nodePly) == win);
            REQUIRE(Score::from_tt((-win).to_tt(nodePly), nodePly) == -win);

            // probed 2 plies further from the root, the win is 2 plies further away
            const auto probed = Score::from_tt(win.to_tt(nodePly), nodePly + 2uz);

            REQUIRE(probed == Score::tb_win(rootPly + 2uz));
            REQUIRE(probed.is_tb_win());
        }
    }
}
