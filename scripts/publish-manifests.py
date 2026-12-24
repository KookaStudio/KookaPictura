#!/usr/bin/env python3
"""Publish a release's winget, scoop, or AUR manifests.

`publish` takes the unpacked KookaPictura-X.Y.Z-package-manifests.tar.gz bundle
that scripts/package-manifests.py generated and publishes one channel:
  winget  a pull request to microsoft/winget-pkgs from the KookaStudio fork
  scoop   a commit to KookaStudio/scoop-bucket
  aur     a push to aur.archlinux.org/kooka-pictura-bin.git

The credential is read from PUBLISH_SECRET: a GitHub token, or the AUR SSH
private key. A channel without one is skipped with a notice. The workflow
.github/workflows/publish-manifests.yml runs this for every release.

Run from the repository root:
  python3 scripts/publish-manifests.py --self-check
  python3 scripts/publish-manifests.py
  python3 scripts/publish-manifests.py publish scoop --version v0.5.0 --manifests DIR
"""
from __future__ import annotations

import argparse
import base64
import contextlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from typing import Callable
import urllib.error
import urllib.request

ROOT = Path(__file__).resolve().parent.parent
WORKFLOW = ROOT / ".github" / "workflows" / "publish-manifests.yml"
RELEASE_WORKFLOW = ROOT / ".github" / "workflows" / "release-please.yml"

SECRETS = {"winget": "WINGET_TOKEN", "scoop": "SCOOP_BUCKET_TOKEN", "aur": "AUR_SSH_KEY"}

SCOOP_REMOTE = "https://github.com/KookaStudio/scoop-bucket.git"
AUR_REMOTE = "ssh://aur@aur.archlinux.org/kooka-pictura-bin.git"
# Its fingerprint is published on https://aur.archlinux.org/.
AUR_HOST_KEY = (
    "aur.archlinux.org ssh-ed25519 "
    "AAAAC3NzaC1lZDI1NTE5AAAAIEuBKrPzbawxA/k2g6NcyV5jmqwJ2s+zpgZGZ7tpLIcN\n"
)
WINGET_UPSTREAM = "microsoft/winget-pkgs"
WINGET_FORK = "KookaStudio/winget-pkgs"
WINGET_ID = "KookaStudio.KookaPictura"
WINGET_PACKAGE = "manifests/k/KookaStudio/KookaPictura"
RELEASE_PAGE = "https://github.com/KookaStudio/KookaPictura/releases/tag/v{version}"

GIT_IDENTITY = {
    "GIT_AUTHOR_NAME": "Kooka Studio",
    "GIT_AUTHOR_EMAIL": "kookastudio@users.noreply.github.com",
    "GIT_COMMITTER_NAME": "Kooka Studio",
    "GIT_COMMITTER_EMAIL": "kookastudio@users.noreply.github.com",
}

COMMIT_MUTATION = """
mutation($input: CreateCommitOnBranchInput!) {
  createCommitOnBranch(input: $input) { commit { oid } }
}
"""

_VERSION = re.compile(r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)")

# (method, path, body) -> (HTTP status, decoded JSON body)
Api = Callable[[str, str, "dict | None"], "tuple[int, object]"]


class PublishError(Exception):
    pass


def release_version(tag: str) -> str:
    version = tag[1:] if tag.startswith("v") else tag
    if not _VERSION.fullmatch(version):
        raise PublishError(f"version must be X.Y.Z (no prerelease), got {tag!r}")
    return version


def bundle_files(folder: Path, names: list[str]) -> dict[str, bytes]:
    missing = [name for name in names if not (folder / name).is_file()]
    if missing:
        raise PublishError(f"missing manifests in {folder}: {', '.join(missing)}")
    return {name: (folder / name).read_bytes() for name in names}


# --- git channels: scoop and the AUR ----------------------------------------


def git(*args: str, env: dict[str, str], cwd: Path | None = None) -> str:
    result = subprocess.run(
        ["git", *args], cwd=cwd, capture_output=True, text=True,
        env={**os.environ, **GIT_IDENTITY, "GIT_TERMINAL_PROMPT": "0", **env},
    )
    if result.returncode != 0:
        raise PublishError(f"git {args[0]} failed: {result.stderr.strip()}")
    return result.stdout


def scoop_version(text: str) -> str:
    return json.loads(text)["version"]


def aur_version(text: str) -> str:
    match = re.search(r"^\s*pkgver = (.+)$", text, re.MULTILINE)
    if not match:
        raise PublishError("the published .SRCINFO has no pkgver")
    return match.group(1)


def version_key(version: str) -> tuple[int, ...]:
    return tuple(int(part) for part in release_version(version).split("."))


def publish_git(
    remote: str,
    files: dict[str, bytes],
    version: str,
    version_file: str,
    read_version: Callable[[str], str],
    env: dict[str, str],
    branch: str | None = None,
) -> str:
    """Commit `files` to the remote; `branch` None means its default branch."""
    with tempfile.TemporaryDirectory(prefix="publish-manifests-") as tmp:
        repo = Path(tmp) / "repo"
        git("clone", "--depth", "1", remote, str(repo), env=env)
        current = repo / version_file
        if current.is_file():
            published = read_version(current.read_text(encoding="utf-8"))
            if version_key(published) > version_key(version):
                raise PublishError(f"{remote} already has the newer version {published}")
        for name, data in files.items():
            path = repo / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        git("add", "--force", "--", *files, env=env, cwd=repo)
        if not git("status", "--porcelain", env=env, cwd=repo).strip():
            return f"{remote} already has {version}"
        git("commit", "-m", f"kooka-pictura: update to {version}", env=env, cwd=repo)
        git("push", "origin", f"HEAD:refs/heads/{branch}" if branch else "HEAD", env=env, cwd=repo)
    return f"pushed {version} to {remote}"


def publish_scoop(version: str, manifests: Path, secret: str, remote: str = SCOOP_REMOTE) -> str:
    source = bundle_files(manifests / "scoop", ["kooka-pictura.json"])
    files = {"bucket/kooka-pictura.json": source["kooka-pictura.json"]}
    # Environment configuration keeps the token out of argv and .git/config.
    basic = base64.b64encode(f"x-access-token:{secret}".encode()).decode()
    env = {
        "GIT_CONFIG_COUNT": "1",
        "GIT_CONFIG_KEY_0": "http.https://github.com/.extraHeader",
        "GIT_CONFIG_VALUE_0": f"Authorization: Basic {basic}",
    }
    return publish_git(remote, files, version, "bucket/kooka-pictura.json", scoop_version, env)


def publish_aur(version: str, manifests: Path, secret: str, remote: str = AUR_REMOTE) -> str:
    files = bundle_files(manifests / "aur" / "kooka-pictura-bin", ["PKGBUILD", ".SRCINFO"])
    with tempfile.TemporaryDirectory(prefix="publish-manifests-ssh-") as tmp:
        key, known_hosts = Path(tmp) / "key", Path(tmp) / "known_hosts"
        key.touch(mode=0o600)
        key.write_text(secret.strip() + "\n", encoding="utf-8")
        known_hosts.write_text(AUR_HOST_KEY, encoding="utf-8")
        ssh = (
            f"ssh -F /dev/null -i '{key}' -o IdentitiesOnly=yes -o BatchMode=yes "
            f"-o StrictHostKeyChecking=yes -o UserKnownHostsFile='{known_hosts}'"
        )
        env = {"GIT_SSH_COMMAND": ssh}
        # The AUR accepts pushes to master only.
        return publish_git(remote, files, version, ".SRCINFO", aur_version, env, branch="master")


# --- winget -----------------------------------------------------------------


def github_api(token: str) -> Api:
    def call(method: str, path: str, body: dict | None = None) -> tuple[int, object]:
        request = urllib.request.Request(
            f"https://api.github.com/{path}",
            method=method,
            data=None if body is None else json.dumps(body).encode(),
            headers={
                "Authorization": f"Bearer {token}",
                "Accept": "application/vnd.github+json",
                "Content-Type": "application/json",
                "User-Agent": "KookaPictura-publish-manifests",
            },
        )
        try:
            with urllib.request.urlopen(request, timeout=60) as response:
                status, data = response.status, response.read()
        except urllib.error.HTTPError as exc:
            status, data = exc.code, exc.read()
        except OSError as exc:
            raise PublishError(f"{method} {path} failed: {exc}") from exc
        try:
            return status, json.loads(data) if data else None
        except ValueError:
            return status, data.decode(errors="replace")

    return call


def expect(api: Api, method: str, path: str, body: dict | None = None) -> object:
    status, data = api(method, path, body)
    if not 200 <= status < 300:
        raise PublishError(f"{method} {path} returned {status}: {json.dumps(data)[:500]}")
    return data


def exists(api: Api, path: str) -> bool:
    status, data = api("GET", path, None)
    if status == 404:
        return False
    if status != 200:
        raise PublishError(f"GET {path} returned {status}: {json.dumps(data)[:500]}")
    return True


def publish_winget(version: str, manifests: Path, secret: str, api: Api | None = None) -> str:
    folder = f"{WINGET_PACKAGE}/{version}"
    names = [f"{WINGET_ID}{part}.yaml" for part in ("", ".installer", ".locale.en-US")]
    files = bundle_files(manifests / "winget" / folder, names)
    api = api or github_api(secret)

    if exists(api, f"repos/{WINGET_UPSTREAM}/contents/{folder}"):
        return f"{WINGET_UPSTREAM} already has {version}"
    owner = WINGET_FORK.split("/")[0]
    branch = f"{WINGET_ID}-{version}"
    open_prs = expect(
        api, "GET", f"repos/{WINGET_UPSTREAM}/pulls?state=open&head={owner}:{branch}"
    )
    if open_prs:
        return f"a pull request is already open: {open_prs[0]['html_url']}"

    head = expect(api, "GET", f"repos/{WINGET_UPSTREAM}/git/ref/heads/master")["object"]["sha"]
    if exists(api, f"repos/{WINGET_FORK}/git/ref/heads/{branch}"):
        expect(api, "DELETE", f"repos/{WINGET_FORK}/git/refs/heads/{branch}")
    # The fork shares upstream's objects, so its own master need not be synced.
    expect(api, "POST", f"repos/{WINGET_FORK}/git/refs", {"ref": f"refs/heads/{branch}", "sha": head})

    kind = "New version" if exists(api, f"repos/{WINGET_UPSTREAM}/contents/{WINGET_PACKAGE}") else "New package"
    title = f"{kind}: {WINGET_ID} version {version}"
    additions = [
        {"path": f"{folder}/{name}", "contents": base64.b64encode(data).decode()}
        for name, data in files.items()
    ]
    commit = expect(api, "POST", "graphql", {
        "query": COMMIT_MUTATION,
        "variables": {"input": {
            "branch": {"repositoryNameWithOwner": WINGET_FORK, "branchName": branch},
            "message": {"headline": title},
            "expectedHeadOid": head,
            "fileChanges": {"additions": additions},
        }},
    })
    if commit.get("errors"):
        raise PublishError(f"createCommitOnBranch failed: {json.dumps(commit['errors'])[:500]}")
    pull = expect(api, "POST", f"repos/{WINGET_UPSTREAM}/pulls", {
        "title": title,
        "head": f"{owner}:{branch}",
        "base": "master",
        "body": f"Submitted by the Kooka Pictura release workflow for {RELEASE_PAGE.format(version=version)}",
        "maintainer_can_modify": False,
    })
    return f"opened {pull['html_url']}"


PUBLISHERS = {"winget": publish_winget, "scoop": publish_scoop, "aur": publish_aur}


def publish(channel: str, tag: str, manifests: Path, secret: str) -> int:
    if not secret.strip():
        print(f"::notice title={channel} not published::The {SECRETS[channel]} secret is not configured.")
        return 0
    try:
        message = PUBLISHERS[channel](release_version(tag), manifests, secret.strip())
    except PublishError as exc:
        print(f"publish-manifests: FAIL: {channel}: {exc}", file=sys.stderr)
        return 1
    print(f"publish-manifests: {channel}: {message}")
    return 0


# --- tree check -------------------------------------------------------------


def workflow_errors(workflow: str, release: str) -> list[str]:
    errors = []
    needles = [
        "workflow_call:",
        "workflow_dispatch:",
        "group: publish-manifests-",
        "fail-fast: false",
        "gh release download",
        "-package-manifests.tar.gz",
        "scripts/publish-manifests.py publish",
        "PUBLISH_SECRET: ${{ secrets[matrix.secret] }}",
    ]
    needles += [f"{{ channel: {channel}, secret: {secret} }}" for channel, secret in SECRETS.items()]
    errors += [f"publish-manifests.yml lacks {n!r}" for n in needles if n not in workflow]
    job = re.search(r"^  publish-manifests:\n((?:    .*\n?)+)", release, re.MULTILINE)
    if not job:
        return errors + ["release-please.yml has no publish-manifests job"]
    needles = [
        "needs: [release-please, package-manifests]",
        "uses: ./.github/workflows/publish-manifests.yml",
        "tag: ${{ needs.release-please.outputs.tag_name }}",
    ]
    needles += [f"{secret}: ${{{{ secrets.{secret} }}}}" for secret in SECRETS.values()]
    errors += [
        f"release-please.yml publish-manifests lacks {n!r}" for n in needles if n not in job.group(1)
    ]
    return errors


# --- self-check -------------------------------------------------------------


def _workspace() -> Path:
    return Path(tempfile.mkdtemp(prefix="publish-manifests-test-", dir=_TEST_ROOT))


_TEST_ROOT: str | None = None


def _bundle(version: str) -> Path:
    """A bundle rendered by the real generator from fake assets."""
    generator = ROOT / "scripts" / "package-manifests.py"
    work = _workspace()
    assets = work / "assets"
    assets.mkdir()
    for name in ("windows-x64-setup.exe", "windows-x64-portable.zip", "x86_64.AppImage", "aarch64.AppImage"):
        (assets / f"KookaPictura-{version}-{name}").write_text(f"{name} {version}\n")
    subprocess.run(
        [sys.executable, str(generator), "generate", "--version", version,
         "--assets", str(assets), "--out", str(work / "out")],
        check=True, capture_output=True,
    )
    return work / "out"


def _bare_repo(branch: str) -> Path:
    path = _workspace() / "remote.git"
    git("init", "--quiet", "--bare", f"--initial-branch={branch}", str(path), env={})
    return path


def _show(repo: Path, branch: str, name: str) -> bytes:
    return subprocess.run(
        ["git", "-C", str(repo), "show", f"{branch}:{name}"], check=True, capture_output=True
    ).stdout


def _commits(repo: Path) -> int:
    return int(git("-C", str(repo), "rev-list", "--all", "--count", env={}))


def _expect_raises(fn, needle: str) -> None:
    try:
        fn()
    except PublishError as exc:
        assert needle in str(exc), f"{needle!r} not in {exc}"
        return
    raise AssertionError(f"expected PublishError containing {needle!r}")


class _FakeGitHub:
    def __init__(self, contents=(), branches=(), pulls=()):
        self.contents, self.branches, self.pulls = set(contents), set(branches), list(pulls)
        self.writes: list[tuple[str, str, dict | None]] = []
        self.graphql_errors: list[dict] = []

    def __call__(self, method, path, body=None):
        if method != "GET":
            self.writes.append((method, path, body))
        if method == "GET" and "/contents/" in path:
            return (200, []) if path.split("/contents/")[1] in self.contents else (404, {})
        if method == "GET" and "/pulls?" in path:
            return 200, self.pulls
        if method == "GET" and path == f"repos/{WINGET_UPSTREAM}/git/ref/heads/master":
            return 200, {"object": {"sha": "upstreamhead"}}
        if method == "GET" and path.startswith(f"repos/{WINGET_FORK}/git/ref/heads/"):
            return (200, {}) if path.rsplit("/", 1)[1] in self.branches else (404, {})
        if method == "DELETE":
            self.branches.remove(path.rsplit("/", 1)[1])
            return 204, None
        if method == "POST" and path == f"repos/{WINGET_FORK}/git/refs":
            name = body["ref"].removeprefix("refs/heads/")
            if name in self.branches:
                return 422, {"message": "Reference already exists"}
            self.branches.add(name)
            return 201, {}
        if method == "POST" and path == "graphql":
            return 200, {"errors": self.graphql_errors} if self.graphql_errors else {"data": {}}
        if method == "POST" and path == f"repos/{WINGET_UPSTREAM}/pulls":
            return 201, {"html_url": "https://example.invalid/pull/1"}
        raise AssertionError(f"unexpected request {method} {path}")


def test_scoop_publishes() -> None:
    remote = _bare_repo("main")
    for count, version in enumerate(("0.5.0", "0.6.0"), start=1):
        bundle = _bundle(version)
        publish_scoop(version, bundle, "token", str(remote))
        expected = (bundle / "scoop" / "kooka-pictura.json").read_bytes()
        assert _show(remote, "main", "bucket/kooka-pictura.json") == expected
        assert _commits(remote) == count


def test_aur_publishes() -> None:
    remote, bundle = _bare_repo("master"), _bundle("0.5.0")
    publish_aur("0.5.0", bundle, "key", str(remote))
    for name in ("PKGBUILD", ".SRCINFO"):
        expected = (bundle / "aur" / "kooka-pictura-bin" / name).read_bytes()
        assert _show(remote, "master", name) == expected, name
    assert _commits(remote) == 1


def test_repeat_is_a_no_op() -> None:
    bundle, scoop, aur = _bundle("0.5.0"), _bare_repo("main"), _bare_repo("master")
    for _ in range(2):
        publish_scoop("0.5.0", bundle, "token", str(scoop))
        publish_aur("0.5.0", bundle, "key", str(aur))
    assert _commits(scoop) == 1 and _commits(aur) == 1


def test_refuses_downgrade() -> None:
    old, new = _bundle("0.9.0"), _bundle("0.10.0")
    scoop, aur = _bare_repo("main"), _bare_repo("master")
    publish_scoop("0.10.0", new, "token", str(scoop))
    publish_aur("0.10.0", new, "key", str(aur))
    _expect_raises(lambda: publish_scoop("0.9.0", old, "token", str(scoop)), "newer version 0.10.0")
    _expect_raises(lambda: publish_aur("0.9.0", old, "key", str(aur)), "newer version 0.10.0")
    assert scoop_version(_show(scoop, "main", "bucket/kooka-pictura.json").decode()) == "0.10.0"
    assert aur_version(_show(aur, "master", ".SRCINFO").decode()) == "0.10.0"


def test_winget_opens_pull_request() -> None:
    bundle = _bundle("0.5.0")
    api = _FakeGitHub()
    publish_winget("0.5.0", bundle, "token", api)
    branch = "KookaStudio.KookaPictura-0.5.0"
    ref, commit, pull = api.writes
    assert ref[2] == {"ref": f"refs/heads/{branch}", "sha": "upstreamhead"}
    commit_input = commit[2]["variables"]["input"]
    assert commit_input["branch"] == {"repositoryNameWithOwner": WINGET_FORK, "branchName": branch}
    assert commit_input["expectedHeadOid"] == "upstreamhead"
    added = {a["path"]: base64.b64decode(a["contents"]) for a in commit_input["fileChanges"]["additions"]}
    folder = bundle / "winget"
    expected = {str(p.relative_to(folder)): p.read_bytes() for p in folder.rglob("*.yaml")}
    assert len(expected) == 3 and added == expected
    assert pull[1] == f"repos/{WINGET_UPSTREAM}/pulls"
    assert pull[2]["head"] == f"KookaStudio:{branch}" and pull[2]["base"] == "master"
    assert pull[2]["title"] == "New package: KookaStudio.KookaPictura version 0.5.0"

    api = _FakeGitHub(contents=[WINGET_PACKAGE])
    publish_winget("0.5.0", bundle, "token", api)
    assert api.writes[-1][2]["title"].startswith("New version: ")

    api = _FakeGitHub()
    api.graphql_errors = [{"message": "denied"}]
    _expect_raises(lambda: publish_winget("0.5.0", bundle, "token", api), "denied")
    assert not any(path.endswith("/pulls") for _, path, _ in api.writes)


def test_winget_repeat_is_a_no_op() -> None:
    bundle = _bundle("0.5.0")
    published = _FakeGitHub(contents=[WINGET_PACKAGE, f"{WINGET_PACKAGE}/0.5.0"])
    submitted = _FakeGitHub(pulls=[{"html_url": "https://example.invalid/pull/1"}])
    for api in (published, submitted):
        publish_winget("0.5.0", bundle, "token", api)
        assert api.writes == []


def test_winget_recreates_stale_branch() -> None:
    api = _FakeGitHub(branches=["KookaStudio.KookaPictura-0.5.0"])
    publish_winget("0.5.0", _bundle("0.5.0"), "token", api)
    assert [method for method, _, _ in api.writes] == ["DELETE", "POST", "POST", "POST"]
    assert api.writes[1][2]["sha"] == "upstreamhead"
    assert api.writes[-1][1] == f"repos/{WINGET_UPSTREAM}/pulls"


def test_refused_input() -> None:
    for tag in ("", "0.6.0-rc.1", "latest", "0.5.0\n"):
        _expect_raises(lambda tag=tag: release_version(tag), "X.Y.Z")
    empty, scoop, aur, api = _workspace(), _bare_repo("main"), _bare_repo("master"), _FakeGitHub()
    _expect_raises(lambda: publish_scoop("0.5.0", empty, "token", str(scoop)), "kooka-pictura.json")
    _expect_raises(lambda: publish_aur("0.5.0", empty, "key", str(aur)), "PKGBUILD")
    _expect_raises(lambda: publish_winget("0.5.0", empty, "token", api), "KookaPictura.yaml")
    assert _commits(scoop) == 0 and _commits(aur) == 0 and api.writes == []
    with contextlib.redirect_stderr(io.StringIO()) as err:
        assert publish("scoop", "0.6.0-rc.1", empty, "hunter2") == 1
    assert "X.Y.Z" in err.getvalue() and "hunter2" not in err.getvalue()


def test_missing_secret_is_skipped() -> None:
    for channel, secret in SECRETS.items():
        with contextlib.redirect_stdout(io.StringIO()) as out:
            assert publish(channel, "v0.5.0", Path("/nonexistent"), "\n") == 0
        assert out.getvalue().startswith(f"::notice title={channel} "), out.getvalue()
        assert secret in out.getvalue()


def test_release_wiring() -> None:
    workflow = WORKFLOW.read_text(encoding="utf-8")
    release = RELEASE_WORKFLOW.read_text(encoding="utf-8")
    assert workflow_errors(workflow, release) == []
    broken = release.replace("needs: [release-please, package-manifests]", "needs: release-please")
    assert any("package-manifests]" in e for e in workflow_errors(workflow, broken))
    broken = release.replace("AUR_SSH_KEY: ${{ secrets.AUR_SSH_KEY }}", "")
    assert any("AUR_SSH_KEY" in e for e in workflow_errors(workflow, broken))
    broken = workflow.replace("fail-fast: false", "")
    assert any("fail-fast" in e for e in workflow_errors(broken, release))


def self_check() -> int:
    global _TEST_ROOT
    tests = [
        test_scoop_publishes,
        test_aur_publishes,
        test_repeat_is_a_no_op,
        test_refuses_downgrade,
        test_winget_opens_pull_request,
        test_winget_repeat_is_a_no_op,
        test_winget_recreates_stale_branch,
        test_refused_input,
        test_missing_secret_is_skipped,
        test_release_wiring,
    ]
    _TEST_ROOT = tempfile.mkdtemp(prefix="publish-manifests-self-check-")
    try:
        for test in tests:
            test()
            print(f"publish-manifests: {test.__name__} OK")
    finally:
        shutil.rmtree(_TEST_ROOT)
    print("publish-manifests: self-check OK")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    sub = parser.add_subparsers(dest="command")
    pub = sub.add_parser("publish", help="publish one channel")
    pub.add_argument("channel", choices=sorted(PUBLISHERS))
    pub.add_argument("--version", required=True, help="release tag or version, e.g. v0.5.0")
    pub.add_argument("--manifests", type=Path, required=True, help="the unpacked manifest bundle")
    args = parser.parse_args(argv)
    if args.self_check:
        return self_check()
    if args.command == "publish":
        # Popped so git and ssh do not inherit it.
        return publish(args.channel, args.version, args.manifests, os.environ.pop("PUBLISH_SECRET", ""))
    errors = workflow_errors(
        WORKFLOW.read_text(encoding="utf-8"), RELEASE_WORKFLOW.read_text(encoding="utf-8")
    )
    for error in errors:
        print(f"publish-manifests: FAIL: {error}", file=sys.stderr)
    if errors:
        return 1
    print("publish-manifests: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
