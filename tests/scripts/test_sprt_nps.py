# ======================================================================================
#
# ░▒▓███████▓▒░░▒▓████████▓▒░▒▓███████▓▒░       ░▒▓███████▓▒░ ░▒▓██████▓▒░▒▓████████▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓███████▓▒░░▒▓██████▓▒░ ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓███████▓▒░░▒▓████████▓▒░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░ ░▒▓██████▓▒░  ░▒▓█▓▒░
#
# ======================================================================================

import importlib.util

from conftest import ACTIONS_DIR, run_script

SCRIPT = ACTIONS_DIR / "run_sprt" / "SPRTNps.py"

# the script only reads files from main(), so it can be imported for its functions
spec = importlib.util.spec_from_file_location("SPRTNps", SCRIPT)
sprt_nps = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sprt_nps)


def game(white: str, black: str, moves: str, fen: str = "") -> str:
    fen_tag = f'[FEN "{fen}"]\n' if fen else ""

    return (
        '[Event "Fastchess Tournament"]\n'
        f'[White "{white}"]\n'
        f'[Black "{black}"]\n'
        f"{fen_tag}"
        '[Result "*"]\n'
        "\n"
        f"{moves}\n\n"
    )


# white searches 1000 nodes in 0.5s on each move, black 3000 in 1s
MOVES = (
    "1. d4 {book} Nf6 {book} "
    "2. c4 {+0.51/8 0.500s, tl=7.914s, latency=0.000s, n=1000, nps=2000} "
    "e6 {-0.81/7 1.000s, tl=7.903s, latency=0.000s, n=3000, nps=3000} "
    "3. Nc3 {+M5/12 0.500s, tl=7.713s, latency=0.000s, n=1000, nps=2000} *"
)


def test_book_moves_are_skipped_and_moves_alternate():
    stats = sprt_nps.read_games(game("Refactor", "Baseline", MOVES))

    assert stats["Refactor"].moves == 2
    assert stats["Refactor"].nodes == 2000
    assert stats["Refactor"].nps() == 2000

    assert stats["Baseline"].moves == 1
    assert stats["Baseline"].nps() == 3000


def test_black_to_move_from_fen():
    fen = "rnbqkbnr/pppppppp/8/8/3P4/8/PPP1PPPP/RNBQKBNR b KQkq - 0 1"

    moves = (
        "1... Nf6 {-0.10/8 1.000s, n=3000, nps=3000} "
        "2. c4 {+0.20/8 0.500s, n=1000, nps=2000} *"
    )

    stats = sprt_nps.read_games(game("Refactor", "Baseline", moves, fen))

    assert stats["Baseline"].nps() == 3000
    assert stats["Refactor"].nps() == 2000


def test_combines_games_with_either_colour():
    text = game("Refactor", "Baseline", MOVES) + game("Baseline", "Refactor", MOVES)

    stats = sprt_nps.combine([sprt_nps.read_games(text)])

    # each engine played 2 white moves (1000 nodes in 0.5s) & 1 black move (3000 in 1s) per game
    assert stats["Refactor"].nodes == 5000
    assert stats["Refactor"].seconds == 2.0
    assert stats["Refactor"].nps() == stats["Baseline"].nps()


def test_summary():
    stats = {
        "Refactor": sprt_nps.EngineStats(nodes=990, seconds=1.0, moves=10),
        "Baseline": sprt_nps.EngineStats(nodes=1000, seconds=1.0, moves=12),
    }

    assert (
        sprt_nps.summary(stats)
        == "NPS: 990 vs 1,000 for the base (-1.00%), over 22 moves"
    )


def test_summary_is_empty_without_both_engines():
    assert sprt_nps.summary({}) == ""
    assert (
        sprt_nps.summary(
            {"Refactor": sprt_nps.EngineStats(nodes=1, seconds=1.0, moves=1)}
        )
        == ""
    )


def test_script_reads_pgn_files(tmp_path):
    pgn = tmp_path / "games.pgn"
    pgn.write_text(
        game("Refactor", "Baseline", MOVES) + game("Baseline", "Refactor", MOVES)
    )

    result = run_script(SCRIPT, pgn)

    assert result.returncode == 0
    assert result.stdout.startswith("NPS: ")
    assert "(+0.00%)" in result.stdout


def test_script_prints_nothing_without_games(tmp_path):
    result = run_script(SCRIPT, tmp_path / "missing-*-games.pgn")

    assert result.returncode == 0
    assert result.stdout == ""
