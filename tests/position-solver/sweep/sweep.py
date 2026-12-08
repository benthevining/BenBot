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

"""Runs ben_bot on every EPD position and records the PV's first move at each depth.

usage: python3 -I sweep.py <engine> <epd file> <out json> [max depth] [seconds] [jobs]

The defaults are depth 24, 120 seconds per position & 6 positions at a time.
"""

import json
import re
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor

import chess

engine, epd_path, out_path = sys.argv[1:4]
max_depth = int(sys.argv[4]) if len(sys.argv) > 4 else 24
seconds = float(sys.argv[5]) if len(sys.argv) > 5 else 120
jobs = int(sys.argv[6]) if len(sys.argv) > 6 else 6


def parse(line):
    board, ops = chess.Board.from_epd(line)
    bm = [m.uci() for m in (ops.get("bm") or [])]
    am = [m.uci() for m in (ops.get("am") or [])]
    ident = ops.get("id", line.split(" bm ")[0])
    return board.fen(), bm, am, ident


def run(entry):
    fen, bm, am, ident = entry
    proc = subprocess.Popen(
        [engine], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1
    )
    proc.stdin.write(f"uci\nucinewgame\nposition fen {fen}\ngo depth {max_depth}\n")
    proc.stdin.flush()

    timer = threading.Timer(
        seconds, lambda: (proc.stdin.write("stop\n"), proc.stdin.flush())
    )
    timer.start()

    depths = {}
    start = time.time()
    for line in proc.stdout:
        m = re.search(r"\bdepth (\d+)\b.*\bpv (\S+)", line)
        if (
            line.startswith("info")
            and m
            and "lowerbound" not in line
            and "upperbound" not in line
        ):
            depths[int(m.group(1))] = (m.group(2), round(time.time() - start, 1))
        if line.startswith("bestmove"):
            break
    timer.cancel()
    try:
        proc.stdin.write("quit\n")
        proc.stdin.flush()
    except BrokenPipeError:
        pass
    proc.wait()

    return {"id": ident, "fen": fen, "bm": bm, "am": am, "depths": depths}


entries = [parse(l) for l in open(epd_path) if l.strip() and not l.startswith("#")]

with ThreadPoolExecutor(jobs) as pool:
    results = list(pool.map(run, entries))

json.dump(results, open(out_path, "w"), indent=1)
print(f"done: {len(results)} positions")
