#!/usr/bin/env python3
"""Select the newest evidence per Qt runner within one build attempt."""

import argparse
import os
from pathlib import Path
import re
import tempfile


def select(directory, build):
    if not build.isdecimal():
        raise ValueError("Missing Qt build attempt")
    latest = {}
    if not directory.is_dir():
        return latest
    for folder in directory.iterdir():
        match = re.fullmatch(rf"qt-result-{build}-([0-3])-(\d+)", folder.name)
        if match and folder.is_dir():
            index, attempt = map(int, match.groups())
            if index not in latest or attempt > latest[index][0]:
                latest[index] = (attempt, folder)
    return {i: folder for i, (_, folder) in latest.items()}


def problems(results, statuses):
    failures = [f"{job}: {status}" for job, status in statuses.items() if status != "success"]
    failures.extend(f"Missing Qt runner {i}" for i in range(4) if i not in results)
    return failures


def check_results():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for name in ("1-0-1", "1-1-2", "1-1-10", "1-2-1", "2-3-1"):
            (root / f"qt-result-{name}").mkdir()
        results = select(root, "1")
        assert problems(results, {}) == ["Missing Qt runner 3"]
        assert results[1].name == "qt-result-1-1-10"
        (root / "qt-result-1-3-3").mkdir()
        results = select(root, "1")
        assert not problems(results, {"build": "success", "shards": "success"})
        for value in ("skipped", "failure", "cancelled", ""):
            assert problems(results, {"shards": value})


def stage():
    latest = select(Path("incoming"), os.environ["BUILD_ATTEMPT"])
    Path("shards").mkdir(exist_ok=True)
    for index, source in latest.items():
        source.rename(Path("shards") / str(index))
    failures = problems(latest, {job: os.environ.get(job, "") for job in
                                 ("CHANGES_RESULT", "BUILD_RESULT", "SHARDS_RESULT")})
    if failures:
        raise SystemExit("\n".join(failures))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    if parser.parse_args().self_check:
        check_results()
    else:
        stage()
