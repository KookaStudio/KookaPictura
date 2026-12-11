# Name the Memory Usage limit when it refuses an edit

## Why

A "not enough memory" refusal always tells the user to close other documents
or free memory (#1820). When the Memory Usage preference is low, the
governor's ceiling is what runs out, not the host's memory. At 5 % on a
29 GB machine the ceiling is 1.2 GB, a 16000 × 16000 document fills it, and
every edit is refused, moving a text layer included, while the host has
13 GB free. Freeing memory does not help; raising Memory Usage does. The
message never mentions it.

## What Changes

- The governor reports which limit leaves the least room: the Memory Usage
  ceiling, a cgroup limit, the host's available memory, or none.
- The control server's `status.memory` object carries that limit as `limit`.
- The governor records, with each refusal, whether the request would fit at
  100 % Memory Usage. When it would, the refusal names the setting, its
  percent and its ceiling, points to Edit > Preferences > Performance, and
  keeps the command's own remedy. This covers the shared message and the
  Move, fill, Free Transform, Image Size and Define Pattern wording. A
  control-server `refused` error for a gated edit says the Memory Usage
  limit is reached. Everything else keeps today's wording.

## Capabilities

- New: `document/memory-limit-refusal`.

## Impact

- `pictura-core` memory governor: `Limit`, `limit_of`, `MemoryStatus::limit`, `setting_refuses`, `refused_by_setting`.
- `pictura-app`: the status JSON field, one test pin
  (`set_memory_host_for_test`), `memory_refused_by_setting`, the refusal presenters and their wording.
- Public docs: `performance.md`.
- No governor policy change: the same edits are refused.
