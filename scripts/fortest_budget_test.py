"""Exercise the header budget guard against an isolated Git tree."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from gate_manifest import ROOT, load, select

GUARD = "scripts/check-fortest-budget.sh"
BUDGET = "scripts/fortest-budget.txt"
# A hook can export GIT_DIR and GIT_INDEX_FILE pointing at the real checkout.
ENV = {key: value for key, value in os.environ.items() if not key.startswith("GIT_")}


def run(root, base, expected):
    result = subprocess.run(
        ["bash", GUARD], cwd=root, env={**ENV, "GUARD_BASE": base},
        capture_output=True, text=True,
    )
    assert result.returncode == expected, result
    return result.stdout + result.stderr


def check_counts(root, base):
    cpp = root / "crates/pictura-app/cpp"
    panel = cpp / "panels"
    (panel / "tests").mkdir(parents=True)
    (panel / "tests/fixture.h").write_text("fixtureForTest")
    (panel / "view.cpp").write_text("viewForTest")
    header = panel / "view.h"
    header.write_text("void aForTest();")
    assert "1/1" in run(root, base, 0)
    header.write_text("void aForTest(); void bForTest();")
    assert "2 ForTest > budget 1" in run(root, base, 1)
    header.write_text("void a();")
    assert "0/1" in run(root, base, 0)


def check_base(root, empty_tree):
    assert "0/1" in run(root, empty_tree, 0)
    assert "cannot resolve GUARD_BASE" in run(root, "missing-ref", 1)


def check_budget(root, base):
    budget = root / BUDGET
    budget.write_text("0\n")
    assert "0/0" in run(root, base, 0)
    for value in ("2\n", "1\n2\n", "-1\n", "9" * 30, ""):
        budget.write_text(value)
        run(root, base, 1)
    budget.unlink()
    run(root, base, 1)


def check_placements():
    rows = load()
    for placement in ("local_fast", "local_full", "ci_guards"):
        selected = select(rows, placement, full_local=True)
        assert any(row["id"] == "fortest-budget" and GUARD in row["command"]
                   for row in selected), placement


if __name__ == "__main__":
    check_placements()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        (root / "scripts").mkdir()
        shutil.copy(ROOT / GUARD, root / GUARD)
        (root / BUDGET).write_text("1\n")
        subprocess.run(["git", "init", "-q"], cwd=root, env=ENV, check=True)
        empty_tree = subprocess.check_output(
            ["git", "write-tree"], cwd=root, env=ENV, text=True,
        ).strip()
        subprocess.run(["git", "add", BUDGET], cwd=root, env=ENV, check=True)
        base = subprocess.check_output(["git", "write-tree"], cwd=root, env=ENV, text=True).strip()
        check_counts(root, base)
        check_base(root, empty_tree)
        check_budget(root, base)
    print("fortest-budget fixtures: OK")
