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
# This script downloads the Syzygy endgame tablebases from lichess, for every table with at
# most the given number of pieces. Each file is checked against lichess's published SHA-256
# checksums, & files that are already in the output directory with the right checksum aren't
# downloaded again, so an interrupted download can be carried on by running it again.
#
# Approximate download sizes, including the tables with fewer pieces (WDL & DTZ):
#   3 pieces: 26 KB, 4 pieces: 4.3 MB, 5 pieces: 984 MB, 6 pieces: 161 GB, 7 pieces: 18.6 TB
# WDL tables are needed for probing in the search, & DTZ tables for ranking the root moves.
#
# Usage: DownloadSyzygy.py <max pieces> <output directory> [--wdl-only] [--jobs N]
# The output directory can then be given to the engine with "setoption name SyzygyPath".

import argparse
import hashlib
import sys
import urllib.request
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

BASE_URL = "https://tablebase.lichess.ovh/tables/standard/"

MIN_PIECES = 3
MAX_PIECES = 7

WDL_SUFFIX = ".rtbw"
DTZ_SUFFIX = ".rtbz"


def piece_count(file_name: str) -> int:
    # table names list each side's pieces, e.g. KRPvKR.rtbw has 5
    return len(Path(file_name).stem.replace("v", ""))


def select_urls(urls: list[str], max_pieces: int, wdl_only: bool) -> list[str]:
    selected = []

    for url in urls:
        name = url.rsplit("/", 1)[-1]

        if not name.endswith((WDL_SUFFIX, DTZ_SUFFIX)):
            continue

        if wdl_only and not name.endswith(WDL_SUFFIX):
            continue

        if piece_count(name) <= max_pieces:
            selected.append(url)

    return selected


def parse_checksums(text: str) -> dict[str, str]:
    # lines are "<sha256>  <file name>"
    checksums = {}

    for line in text.splitlines():
        parts = line.split()

        if len(parts) == 2:
            checksums[parts[1]] = parts[0].lower()

    return checksums


def parse_sizes(text: str) -> dict[str, int]:
    # lines are "<size in bytes>\t<file name>"
    sizes = {}

    for line in text.splitlines():
        parts = line.split()

        if len(parts) == 2 and parts[0].isdigit():
            sizes[parts[1]] = int(parts[0])

    return sizes


def format_size(num_bytes: int) -> str:
    size = float(num_bytes)

    for unit in ("B", "KB", "MB", "GB"):
        if size < 1000:
            return f"{size:.0f} {unit}"
        size /= 1000

    return f"{size:.1f} TB"


def fetch_text(url: str) -> str:
    with urllib.request.urlopen(url, timeout=60) as response:
        return response.read().decode("utf-8")


def file_sha256(path: Path) -> str:
    digest = hashlib.sha256()

    with path.open("rb") as file:
        for chunk in iter(lambda: file.read(1 << 20), b""):
            digest.update(chunk)

    return digest.hexdigest()


def download(url: str, out_dir: Path, checksum: str) -> str:
    name = url.rsplit("/", 1)[-1]
    path = out_dir / name

    if path.exists() and file_sha256(path) == checksum:
        return f"{name}: already downloaded"

    # downloads to a temporary file first, so that a partial download is never mistaken for a table
    part = out_dir / (name + ".part")

    with urllib.request.urlopen(url, timeout=60) as response, part.open("wb") as file:
        for chunk in iter(lambda: response.read(1 << 20), b""):
            file.write(chunk)

    if file_sha256(part) != checksum:
        part.unlink()
        raise RuntimeError(f"{name}: checksum doesn't match")

    part.replace(path)

    return f"{name}: downloaded"


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Downloads Syzygy endgame tablebases from lichess"
    )
    parser.add_argument(
        "max_pieces",
        type=int,
        choices=range(MIN_PIECES, MAX_PIECES + 1),
        metavar="max_pieces",
        help=f"download every table with at most this many pieces ({MIN_PIECES} to {MAX_PIECES})",
    )
    parser.add_argument(
        "out_dir", type=Path, help="the directory to download the tables to"
    )
    parser.add_argument(
        "--wdl-only",
        action="store_true",
        help="skip the DTZ tables, which are only used at the root",
    )
    parser.add_argument(
        "--jobs", type=int, default=8, help="the number of files to download at once"
    )

    args = parser.parse_args()

    urls = select_urls(
        fetch_text(BASE_URL + "download.txt").splitlines(),
        args.max_pieces,
        args.wdl_only,
    )
    checksums = parse_checksums(fetch_text(BASE_URL + "sha256"))
    sizes = parse_sizes(fetch_text(BASE_URL + "bytes.tsv"))

    names = [url.rsplit("/", 1)[-1] for url in urls]

    missing = [name for name in names if name not in checksums]

    if missing:
        print(f"No checksum published for: {', '.join(missing)}", file=sys.stderr)
        return 1

    total = sum(sizes.get(name, 0) for name in names)

    print(f"Downloading {len(urls)} tables ({format_size(total)}) to {args.out_dir}")

    args.out_dir.mkdir(parents=True, exist_ok=True)

    failures = 0

    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        futures = [
            pool.submit(download, url, args.out_dir, checksums[name])
            for url, name in zip(urls, names)
        ]

        for done, future in enumerate(as_completed(futures), start=1):
            try:
                message = future.result()
            except Exception as error:  # pylint: disable=broad-exception-caught
                failures += 1
                message = f"error: {error}"

            print(f"[{done}/{len(futures)}] {message}", flush=True)

    if failures:
        print(
            f"{failures} tables failed to download; run the script again to retry them",
            file=sys.stderr,
        )
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main())
