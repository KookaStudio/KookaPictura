# GCC and Clang evaluation for Linux development

**Decision, 31 December 2026 ([#2065](https://github.com/KookaStudio/KookaPictura/issues/2065)).**
Keep GCC for Linux development and Qt CI. Drop automatic Clang 23 selection
and the additional Clang CI job. Packaging stays unchanged. Clang shortened
local shell builds, but the experiment did not establish a repeatable reduction
in end-to-end CI time that would justify maintaining a second toolchain.

## Local development builds

At `8798691c2`, both compilers used the same Docker image, Qt 6.11.1, LLD
23.1.5, precompiled headers (PCH) and eight Ninja jobs. The container had
12 CPUs and 12 GiB of memory. Each value is the median of three runs.

| Operation | GCC 16.2.1 | Clang 23.1.5 |
| --- | ---: | ---: |
| Rebuild native shell including PCH and link | 158.461 s | 127.090 s |
| Edit `frame_open.cpp` and relink | 2.192 s | 1.778 s |
| No changes | 0.716 s | 0.490 s |

Clang saved 19.8% on the shell rebuild and 0.414 s on the sampled edit.
Each build reused its own Rust and CXX-Qt outputs. Filesystem caches could
stay warm. These timings exclude the initial Rust build, test execution and
release packaging.

## GitHub Actions

The three jobs below used the same merge revision, `bf5fcd46b`. Build time
includes the application and remaining Qt test targets. Job time also includes
setup, tests and other workflow steps. Hits count C/C++ sccache requests only.

| Job | C/C++ hits | Build | CTest | Whole job |
| --- | ---: | ---: | ---: | ---: |
| [GCC](https://github.com/KookaStudio/KookaPictura/actions/runs/53007046614/job/164127355680) | 1,400/1,537 (91.09%) | 412.4 s | 1,050.8 s | 25m 59s |
| [Clang, cold](https://github.com/KookaStudio/KookaPictura/actions/runs/53007046614/job/164127355735) | 19/1,539 (1.23%) | 1,444.9 s | 1,595.6 s | 52m 15s |
| [Clang, rerun](https://github.com/KookaStudio/KookaPictura/actions/runs/53007046614/job/164155992041) | 1,535/1,539 (99.74%) | 480.8 s | 1,694.4 s | 37m 44s |

GCC ran without PCH and missed the build-tree cache. Clang used PCH with
build-tree caching disabled. Rust sccache hit rates exceeded 98% throughout.
The Clang rerun recovered most of the build-time gap, but CTest alone took
about 644 s longer than in the GCC job. The ordering reversed in
[an earlier run](https://github.com/KookaStudio/KookaPictura/actions/runs/52999349759)
at `138d37ac8`, where GCC spent 1,740.4 s in CTest and Clang spent 1,284.6 s.
Different PCH settings, unequal cache histories and variable test times
prevent attributing the job-time difference to the compiler.

## Improvements retained

- Scope the Performance Preferences history callback to the lifetime of its
  captured counter. In a separate local Clang run, the original test crashed
  when the history-trimming case preceded the persistence case. Changing only
  the connection context fixed the reproducing pair and the full suite.
- Run Recovery, UI Localization and RTL Interface Layout individually under
  CTest. All three timed out under concurrent load and passed serially with
  their original limits.
- Let trusted same-repository pull requests reuse their own sccache writes.
  Keep untrusted runs read-only and clean up caches for closed pull requests.
  Report cache pressure and separate Rust and C/C++ statistics before CTest
  so a high Rust hit rate cannot hide a cold C++ cache.
