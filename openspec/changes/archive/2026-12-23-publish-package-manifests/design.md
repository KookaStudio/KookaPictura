# Design: publish-package-manifests

## One script, one channel per run

`scripts/publish-manifests.py publish <winget|scoop|aur> --version <tag>
--manifests <dir>` reads the unpacked release bundle, so what is published is
exactly what the release carries. The credential comes from `PUBLISH_SECRET`;
when it is empty the script prints a GitHub `::notice::` and exits 0. Any other
failure exits 1.

## scoop and AUR

Both are a git repository with one package. The script clones it, copies the
files, commits, and pushes. It pushes nothing when the files are unchanged, and
refuses to replace a newer published version, so dispatching an old tag cannot
downgrade users. An empty repository (a new bucket, or an AUR package that does
not exist yet) is a valid starting point.

- scoop: `bucket/kooka-pictura.json`, over HTTPS. The token travels as an
  `http.extraHeader` set through `GIT_CONFIG_*` environment variables, so it is
  not in a command line, a URL, or `.git/config`.
- AUR: `PKGBUILD` and `.SRCINFO`, pushed to `master` (the only branch the AUR
  accepts) over SSH. The key is written to a `0600` temporary file, and the AUR
  ed25519 host key is pinned in the script.

## winget

`winget-pkgs` is too large to clone for three files, so the script uses the
GitHub API: it creates a branch in the fork at upstream's `master`, commits the
files with the GraphQL `createCommitOnBranch` mutation, and opens the pull
request. It does nothing when upstream already has the version or a pull
request for the branch is open. A branch left by a failed run is recreated.

The token must be a classic one with `public_repo`: a fine-grained token cannot
open a pull request in a repository its owner does not control.

## Workflow

`publish-manifests.yml` is separate from `package-manifests.yml`, so
regenerating a bundle never publishes it. A `fail-fast: false` matrix keeps one
channel's failure from stopping the others, and each job sees only its own
secret.

## AUR package method

The marker is `aur`. The method uses the package manager, never self-updates,
and has no release asset. The AUR has no official client, so the banner shows
`yay -S kooka-pictura-bin`, the most common helper, next to the release page.
