# Rust target caching in Linux CI

**Decision, 2 January 2027 ([#1056](https://github.com/KookaStudio/KookaPictura/issues/1056)).**
Keep target caching for lint, workspace tests and renderer tests. Lint and
renderer jobs finished substantially faster on exact hits. Test results varied,
and the sample does not establish a separate benefit for the workspace job
since the split. The inventory shows no direct evidence of these keys evicting
other caches.

## Rollout on master

[PR #1055](https://github.com/KookaStudio/KookaPictura/pull/1055) enabled target
caching alongside the Cargo registry. Each row links to a push on 30 October
2026 (UTC). Times are whole job seconds from start to completion, including
cache restore and save. The second push after rollout confirmed both hits
but ended too early to measure either job.

| Run | Cache result | lint (s) | test (s) |
|---|---|---:|---:|
| [15:22](https://github.com/KookaStudio/KookaPictura/actions/runs/41080094334) | Registry only | 310 | 473 |
| [16:16](https://github.com/KookaStudio/KookaPictura/actions/runs/41088400807) | First push, targets saved | 317 | 440 |
| [17:03](https://github.com/KookaStudio/KookaPictura/actions/runs/41095423935) | Second push, exact hits | Cancelled | Cancelled |
| [17:06](https://github.com/KookaStudio/KookaPictura/actions/runs/41095682134) | Exact hits, both jobs finished before workflow cancellation | 166 | 475 |
| [17:17](https://github.com/KookaStudio/KookaPictura/actions/runs/41097263150) | Exact hits, first successful warm workflow | 206 | 367 |

The initial compressed archives were 269.0 MiB for lint and 198.1 MiB for
test, respectively 2.63% and 1.93% of a 10 GiB budget. The first successful
warm workflow took 104 s less for lint and 106 s less for test than the
registry-only run. The preceding completed test took 2 s longer. Source
changes, runner speed and sccache can all affect these comparisons.

## After the test split

In [CI](../../.github/workflows/ci.yml), `test` now checks both test results.
The workspace job retained the original `test` key. Each job below saves its
own cache only on master. The columns compare [31 December 2026 at 23:57
UTC](https://github.com/KookaStudio/KookaPictura/actions/runs/53056589575)
with [1 January 2027 at 15:28 UTC](https://github.com/KookaStudio/KookaPictura/actions/runs/53158816040).
The last two columns include registry material in each compressed archive.

| Job (shared key) | Dec 31 wall (s) | Jan 1 wall (s) | Jan 1 restore (s) | MiB | Share of 10 GiB |
|---|---:|---:|---:|---:|---:|
| lint (`lint`) | 185 | 154 | 13 | 566.5 | 5.53% |
| test-workspace (`test`) | 737 | 571 | 16 | 603.8 | 5.90% |
| test-renderer (`test-renderer`) | 353 | 247 | 8 | 240.6 | 2.35% |

Only the renderer started cold on 31 December. Its test build fell from
219 s to 108 s on an exact hit. Lint and workspace had exact hits on both
runs. There was no cold workspace run in the sample after the split, and the
old combined test job also built the renderer.

## Shared storage

The [Actions inventory](https://github.com/KookaStudio/KookaPictura/actions/caches)
and repository usage API on 2 January 2027 showed 7,349 entries totalling
9,169,597,601 bytes (8.54 GiB). The three active Linux target archives used
1,479,386,831 bytes (1.38 GiB, 13.78% of the reference budget). Another
generation of all three would nearly fill that budget, shared with sccache,
Qt, ImageMagick and other jobs.

[GitHub documents a configurable 10 GB default and eviction by oldest access](https://docs.github.com/en/actions/reference/workflows-and-actions/dependency-caching#usage-limits-and-eviction-policy).
The storage-limit API returned HTTP 402, so the percentages use 10 GiB
(10,737,418,240 bytes) as a reference. Revisit the workspace key first if
other caches repeatedly disappear after target saves. Compare completed
workspace misses and hits under the same workflow before dropping it.
