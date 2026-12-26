## Context

The clone already opts into tracked hooks for worktree setup. The PR job reads
commitlint.config.mjs from the base SHA. Keep both integration points.

## Decisions

Use a [local commitlint plugin](https://commitlint.js.org/reference/plugins.html)
to inspect the subject, so a body reference cannot satisfy the header rule.
Allow the docs guard marker and the exact release-please version header observed
in this repository. Limit [ignored messages](https://commitlint.js.org/reference/configuration.html)
to merge headers so bare versions and unnumbered reverts cannot bypass the rule. Retain the PR range
action and its trusted base checkout so forks cannot change their own checks.

Use Git's [commit-msg hook](https://git-scm.com/docs/githooks#_commit_msg) and
the local [commitlint CLI](https://commitlint.js.org/reference/cli.html) with
`--edit` for the supplied file. No network access or Git configuration changes
are required during a commit.

## Risks and rollout

A previously opted-in clone may lack dependencies after checkout. Fail with the
install command. Keep npm installation explicit and scoped to each worktree.
The base-revision policy takes effect for PRs targeting a revision containing
this change. The isolated check exercises the new policy before rollout.
