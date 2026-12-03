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

from conftest import REPO_ROOT, run_script

SCRIPT = REPO_ROOT / "scripts" / "DownloadSyzygy.py"

# the script only downloads from main(), so it can be imported for its functions
spec = importlib.util.spec_from_file_location("DownloadSyzygy", SCRIPT)
download = importlib.util.module_from_spec(spec)
spec.loader.exec_module(download)

BASE = "https://tablebase.lichess.ovh/tables/standard/"

URLS = [
    BASE + "3-4-5-wdl/KPvK.rtbw",
    BASE + "3-4-5-dtz/KPvK.rtbz",
    BASE + "3-4-5-wdl/KRvKP.rtbw",
    BASE + "3-4-5-dtz/KRvKP.rtbz",
    BASE + "3-4-5-wdl/KRPvKR.rtbw",
    BASE + "6-wdl/KRPPvKR.rtbw",
    BASE + "3-4-5-wdl/README.txt",
]


def test_piece_count():
    assert download.piece_count("KPvK.rtbw") == 3
    assert download.piece_count("KRvKP.rtbz") == 4
    assert download.piece_count("KRPvKR.rtbw") == 5
    assert download.piece_count("KQRBvKQN.rtbw") == 7


def test_select_urls_includes_tables_with_fewer_pieces():
    assert download.select_urls(URLS, 4, False) == URLS[:4]


def test_select_urls_wdl_only():
    assert download.select_urls(URLS, 5, True) == [URLS[0], URLS[2], URLS[4]]


def test_select_urls_skips_files_that_arent_tables():
    assert all(
        url.endswith((".rtbw", ".rtbz")) for url in download.select_urls(URLS, 7, False)
    )


def test_parse_checksums():
    text = "02FD2BDC  KPvK.rtbw\nad01af20  KPvK.rtbz\n\n"

    assert download.parse_checksums(text) == {
        "KPvK.rtbw": "02fd2bdc",
        "KPvK.rtbz": "ad01af20",
    }


def test_parse_sizes():
    text = "7824\tKPvK.rtbw\n4176\tKPvK.rtbz\n"

    assert download.parse_sizes(text) == {"KPvK.rtbw": 7824, "KPvK.rtbz": 4176}


def test_format_size():
    assert download.format_size(500) == "500 B"
    assert download.format_size(25824) == "26 KB"
    assert download.format_size(983957920) == "984 MB"
    assert download.format_size(18550113699360) == "18.6 TB"


def test_rejects_out_of_range_piece_counts(tmp_path):
    for pieces in ("2", "8"):
        result = run_script(SCRIPT, pieces, tmp_path)

        assert result.returncode != 0
        assert "invalid choice" in result.stderr
