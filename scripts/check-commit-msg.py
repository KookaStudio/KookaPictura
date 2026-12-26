#!/usr/bin/env python3
"""Exercise the tracked hook with the locked tools in a disposable Git repository."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def run(repo, *args, succeeds=True):
    env = {key: value for key, value in os.environ.items() if not key.startswith("GIT_")}
    env.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1")
    result = subprocess.run(args, cwd=repo, env=env, text=True, capture_output=True)
    if (result.returncode == 0) != succeeds:
        raise AssertionError(f"{args} returned {result.returncode}\n{result.stdout}{result.stderr}")
    return result


def lint(repo, message, succeeds=True):
    path = repo / "message with spaces"
    path.write_text(message + "\n", encoding="utf-8")
    return run(repo, ".githooks/commit-msg", str(path), succeeds=succeeds)


def missing_install(repo):
    result = lint(repo, "fix: valid message (#1)", succeeds=False)
    if "npm ci" not in result.stderr:
        raise AssertionError(result.stderr)


def allowed_headers(repo):
    for kind in "feat fix docs style refactor perf test build ci chore revert".split():
        lint(repo, f"{kind}: update example (#69)")
    lint(repo, "fix(codec): RLE row padding (#12)")
    lint(repo, "docs: record free-transform-quad (#21) TASK-ALLOWS-DOCS")


def invalid_headers(repo):
    for message in (
        "bug: typo (#69)",
        "v1.2.3",
        'Revert "unnumbered commit"',
        "fix: typo",
        "fix: typo\n\nSee (#69)",
        "fix: typo (#69) more",
        "fix: typo (#0)",
        "fix: typo (#abc)",
        "fix: typo(#69)",
        "fix: (#69)",
        "fix: typo TASK-ALLOWS-DOCS",
    ):
        lint(repo, message, succeeds=False)


def automation_headers(repo):
    lint(repo, "Merge branch 'master' into topic")
    lint(repo, "Merge remote-tracking branch 'origin/master'")
    lint(repo, "Merge pull request #69 from owner/topic")
    lint(repo, "Merge changes into one file", succeeds=False)
    lint(repo, "Automatic merge of settings", succeeds=False)
    lint(repo, "chore(master): release 0.6.0")
    lint(repo, "chore(master): release 0.6.0 extra", succeeds=False)
    lint(repo, "chore(master): release notes", succeeds=False)
    lint(repo, "chore: clean up", succeeds=False)


def git_hook(repo):
    commit = ("git", "commit", "--allow-empty", "-m")
    run(repo, *commit, "fix: missing issue", succeeds=False)
    run(repo, *commit, "fix: valid message (#69)")
    if run(repo, "git", "rev-list", "--count", "HEAD").stdout.strip() != "1":
        raise AssertionError("Expected only the valid commit")


def autosquash_headers(repo):
    run(repo, "git", "commit", "--allow-empty", "--fixup", "HEAD")
    for directive in ("fixup", "squash", "amend"):
        lint(repo, f"{directive}! feat(codec)!: add a (#2)")
        lint(repo, f"{directive}! fix: missing issue", succeeds=False)
        lint(repo, f"{directive}! bug: invalid type (#2)", succeeds=False)
    lint(repo, "fixup! fixup! docs: update guide (#69) TASK-ALLOWS-DOCS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true", required=True)
    parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="commit hook ") as folder:
        repo = Path(folder)
        run(repo, "git", "init", "--quiet")
        run(repo, "git", "config", "user.name", "Hook Test")
        run(repo, "git", "config", "user.email", "test@example.invalid")
        run(repo, "git", "config", "core.hooksPath", ".githooks")
        (repo / ".githooks").mkdir()
        for name in (".githooks/commit-msg", "commitlint.config.mjs"):
            shutil.copy2(ROOT / name, repo / name)
        missing_install(repo)
        (repo / "node_modules").symlink_to(ROOT / "node_modules", target_is_directory=True)
        allowed_headers(repo)
        invalid_headers(repo)
        automation_headers(repo)
        git_hook(repo)
        autosquash_headers(repo)
    print("Commit message checks passed")


if __name__ == "__main__":
    main()
