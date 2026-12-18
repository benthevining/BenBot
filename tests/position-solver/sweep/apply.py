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

"""Sets every solver test to 1 ply past where main settles & adds new stable positions.

usage: python3 -I apply.py <sweep json> <suites epd> <solver data dir>
"""

import glob
import json
import os
import re
import sys

import chess

sweep_path, suites_path, data_dir = sys.argv[1:4]

MIN_CONFIRMING = 3  # depths past the settle depth that must agree, for a new position
MAX_NEW_DEPTH = 21


def key(fen):
    return " ".join(fen.split()[:4])


def settle_of(r):
    depths = {int(d): m for d, (m, _) in r["depths"].items()}
    if not depths:
        return None, 0
    good = lambda m: (m == r["bm"][0]) if r["bm"] else (m not in r["am"])
    settle = None
    for d in sorted(depths, reverse=True):
        if not good(depths[d]):
            break
        settle = d
    return settle, max(depths)


sweep = {key(r["fen"]): r for r in json.load(open(sweep_path))}

FILE_FOR = [
    (r"^BK\.", "BratkoKopec.epd"),
    (r"^CCR", "CCROneHour.epd"),
    (r"^position ", "Kaufman.epd"),
    (r"^LCTII\.", "LCT.epd"),
]


def natural(ident):
    return [int(t) if t.isdigit() else t for t in re.split(r"(\d+)", ident)]


changes = []
tested = set()
files = {}
for path in sorted(glob.glob(os.path.join(data_dir, "*.epd"))):
    lines = [l.rstrip("\n") for l in open(path) if l.strip()]
    out = []
    for line in lines:
        board, ops = chess.Board.from_epd(line)
        k = key(board.fen())
        tested.add(k)
        depth = int(ops["depth"])
        r = sweep.get(k)
        new = depth
        if r:
            settle, deepest = settle_of(r)
            if settle is not None and deepest >= settle + 1:
                new = settle + 1
        if new != depth:
            changes.append(
                f"{os.path.basename(path)} {ops.get('id')}: {depth} -> {new}"
            )
            line = re.sub(r"\bdepth \d+;", f"depth {new};", line)
        out.append(line)
    files[os.path.basename(path)] = out

added = []
for line in open(suites_path):
    if not line.strip() or line.startswith("#"):
        continue
    board, ops = chess.Board.from_epd(line)
    k = key(board.fen())
    if k in tested or k not in sweep:
        continue
    settle, deepest = settle_of(sweep[k])
    if (
        settle is None
        or deepest - settle < MIN_CONFIRMING
        or settle + 1 > MAX_NEW_DEPTH
    ):
        continue
    ident = ops["id"]
    target = next((f for pat, f in FILE_FOR if re.match(pat, ident)), None)
    if target is None:
        continue
    new_id = (
        f"Kaufman #{int(ident.split()[1])}" if ident.startswith("position ") else ident
    )
    line = line.rstrip("\n").replace(
        f'id "{ident}";', f'depth {settle + 1}; id "{new_id}";'
    )
    files[target].append(line)
    added.append(f"{target} {new_id}: depth {settle + 1}")

for name, lines in files.items():
    if name in {f for _, f in FILE_FOR}:
        lines.sort(key=lambda l: natural(chess.Board.from_epd(l)[1].get("id", "")))
    open(os.path.join(data_dir, name), "w").write("\n".join(lines) + "\n")

print("changed:", *changes, sep="\n  ")
print("added:", *added, sep="\n  ")
