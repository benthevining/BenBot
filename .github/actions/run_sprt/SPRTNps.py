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
# This script reads the PGNs from an SPRT test's games & prints each engine's nodes per second,
# as a line of Markdown for the PR comment. fastchess writes each move's nodes & search time in
# its comment, so an engine's NPS is its total nodes over its total search time. Both engines
# play the same games on the same runners, so a gap between them shows a speed change that
# might not show up on other hardware (a 1-2% NPS loss on CI's x86 runners cost several Elo in #767).
#
# Usage: SPRTNps.py <pgn files...>
# Prints nothing if the PGNs have no moves with nodes & times, e.g. if no games were played.

import re
import sys
from dataclasses import dataclass
from pathlib import Path

# the engine names given to fastchess in tests/fastchess/CMakeLists.txt
NEW_ENGINE = "Refactor"
BASE_ENGINE = "Baseline"

MOVE_COMMENT = re.compile(r"\{([^}]*)\}")
NODES = re.compile(r"\bn=(\d+)")
SEARCH_TIME = re.compile(r"/\d+ (\d+(?:\.\d+)?)s\b")


@dataclass
class EngineStats:
    nodes: int = 0
    seconds: float = 0.0
    moves: int = 0

    def nps(self) -> float:
        return self.nodes / self.seconds if self.seconds > 0 else 0.0


def read_games(text: str) -> dict[str, EngineStats]:
    stats: dict[str, EngineStats] = {}

    for game in text.split("[Event ")[1:]:
        white = re.search(r'\[White "([^"]+)"\]', game)
        black = re.search(r'\[Black "([^"]+)"\]', game)

        if not white or not black:
            continue

        # a game from a FEN with black to move starts with black's move
        fen = re.search(r'\[FEN "[^ ]+ ([wb])', game)
        black_first = fen is not None and fen.group(1) == "b"

        movers = (
            (black.group(1), white.group(1))
            if black_first
            else (white.group(1), black.group(1))
        )

        # every move has 1 comment ({book} for book moves), so the comments alternate between the engines
        moves = game.split("\n\n", 1)[-1]

        for index, comment in enumerate(MOVE_COMMENT.findall(moves)):
            nodes = NODES.search(comment)
            seconds = SEARCH_TIME.search(comment)

            if not nodes or not seconds:
                continue

            engine = stats.setdefault(movers[index % 2], EngineStats())
            engine.nodes += int(nodes.group(1))
            engine.seconds += float(seconds.group(1))
            engine.moves += 1

    return stats


def combine(all_stats: list[dict[str, EngineStats]]) -> dict[str, EngineStats]:
    combined: dict[str, EngineStats] = {}

    for stats in all_stats:
        for name, engine in stats.items():
            total = combined.setdefault(name, EngineStats())
            total.nodes += engine.nodes
            total.seconds += engine.seconds
            total.moves += engine.moves

    return combined


def summary(stats: dict[str, EngineStats]) -> str:
    new = stats.get(NEW_ENGINE)
    base = stats.get(BASE_ENGINE)

    if not new or not base or new.nps() <= 0 or base.nps() <= 0:
        return ""

    change = (new.nps() / base.nps() - 1) * 100

    return (
        f"NPS: {new.nps():,.0f} vs {base.nps():,.0f} for the base ({change:+.2f}%), "
        f"over {new.moves + base.moves:,} moves"
    )


def main() -> int:
    # an unmatched glob is passed through as-is, so missing files are skipped
    paths = [Path(arg) for arg in sys.argv[1:] if Path(arg).is_file()]

    stats = combine([read_games(path.read_text(errors="replace")) for path in paths])

    line = summary(stats)

    if line:
        print(line)

    return 0


if __name__ == "__main__":
    sys.exit(main())
