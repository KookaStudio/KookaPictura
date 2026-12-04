## Design

GitHub blocks `pull_request_target` under the default policy for public
repositories. Both pinned validators support `pull_request` and use the pull
request API for the metadata they validate. The workflow retains its existing
PR activity types and its read-only token permissions.

The commit job checks out `github.event.pull_request.base.sha` with checkout
credentials disabled. The action therefore loads the repository's commitlint
configuration from the target revision while the PR event identifies the commit
messages to lint.

## Verification

Verify the workflow configuration locally. Actual event delivery, fork token
availability, and published job results require GitHub Actions.
