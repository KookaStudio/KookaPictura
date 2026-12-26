#!/usr/bin/env bash
# Keep the production header hook budget lower-only (AGENTS.md rule 11).
set -euo pipefail
cd "$(dirname "$0")/.."

budget_file=scripts/fortest-budget.txt
# Reject numbers outside signed shell arithmetic before comparing counts.
if ! mapfile -t lines < "$budget_file" ||
    [[ ${#lines[@]} != 1 || ! ${lines[0]} =~ ^(0|[1-9][0-9]{0,17})$ ]]; then
    echo "check-fortest-budget: FAILED (expected one nonnegative integer in $budget_file)" >&2
    exit 1
fi
budget=${lines[0]}

# The initial rollout and source exports have no previous budget.
base=${GUARD_BASE:-}
if [[ -z $base ]]; then
    base=$(git merge-base HEAD master 2>/dev/null ||
        git merge-base HEAD origin/master 2>/dev/null || echo HEAD)
elif ! git rev-parse --verify -q "$base^{tree}" >/dev/null; then
    echo "check-fortest-budget: FAILED (cannot resolve GUARD_BASE $base)" >&2
    exit 1
fi
if previous=$(git show "$base:$budget_file" 2>/dev/null) && [ "$budget" -gt "$previous" ]; then
    echo "check-fortest-budget: FAILED (budget increased from $previous to $budget)" >&2
    exit 1
fi

# grep returns 1 for an empty match set. Keep read errors fatal under pipefail.
count=$(
    { grep -rhoF --include='*.h' --exclude-dir=tests ForTest crates/pictura-app/cpp || [[ $? == 1 ]]; } |
        wc -l
)
if [ "$count" -gt "$budget" ]; then
    echo "check-fortest-budget: FAILED ($count ForTest > budget $budget)" >&2
    exit 1
fi
echo "check-fortest-budget: OK ($count/$budget)"
