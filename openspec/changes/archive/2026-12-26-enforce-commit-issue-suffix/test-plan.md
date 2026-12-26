# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| allowed_headers | Lint all types, scoped acronym and docs marker through Git's hook. | All pass. | `check-commit-msg::allowed_headers` |
| invalid_headers | Lint missing, misplaced, malformed and body-only issues and an unknown type. | Each fails. | `check-commit-msg::invalid_headers` |
| automation_headers | Lint Git merge headers, merge-like prose, exact and malformed release titles, and unnumbered chores. | Only automation headers pass. | `check-commit-msg::automation_headers` |
| git_hook | Attempt invalid then valid commits in an isolated repository. | Only the latter lands. | `check-commit-msg::git_hook` |
| missing_install | Invoke the hook before installing dependencies. | It fails and names npm ci. | `check-commit-msg::missing_install` |
