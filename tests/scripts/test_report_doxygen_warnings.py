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
import json

from conftest import ACTIONS_DIR, run_script

SCRIPT = ACTIONS_DIR / "build_docs" / "ReportDoxygenWarnings.py"

# the second warning takes 2 lines, as Doxygen's list of undocumented parameters does
LOG = (
    "/repo/libbenbot/a.hpp:12: warning: Unsupported xml/html tag <empty> found\n"
    "/repo/libbenbot/b.hpp:117: warning: The following parameter of f(int x) is not documented:\n"
    "  parameter 'x'\n"
    "\n"
)


def test_summary_counts_warnings_not_lines(write_log):
    result = run_script(SCRIPT, "--summary", f"--doxygen-log={write_log(LOG)}")

    assert result.returncode == 0, result.stderr
    assert json.loads(result.stdout)["summary"] == "Doxygen produced 2 warnings"


def test_summary_with_no_warnings(write_log):
    result = run_script(SCRIPT, "--summary", f"--doxygen-log={write_log('')}")

    assert result.returncode == 0, result.stderr
    assert json.loads(result.stdout)["summary"] == "No warnings produced."


def test_annotations_include_continuation_lines(write_log):
    result = run_script(
        SCRIPT, f"--doxygen-log={write_log(LOG)}", "--repo-root", "/repo"
    )

    assert result.returncode == 0, result.stderr

    annotations = json.loads(result.stdout)

    assert len(annotations) == 2

    assert annotations[0]["path"] == "libbenbot/a.hpp"
    assert annotations[0]["start_line"] == 12
    assert annotations[0]["message"] == "Unsupported xml/html tag <empty> found"

    assert annotations[1]["path"] == "libbenbot/b.hpp"
    assert annotations[1]["start_line"] == 117
    assert annotations[1]["message"] == (
        "The following parameter of f(int x) is not documented:\n  parameter 'x'"
    )
