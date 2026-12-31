# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| clang23 | Simulate matching versioned and unversioned drivers, then build the real bridge in CI. | The preferred driver wins and the bridge builds with it. | `check-clang-selection::check_preference` |
| fallback | Simulate missing, failing and wrong-major drivers. | CMake receives no compiler override. | `check-clang-selection::check_fallback` |
| preserve | Exercise explicit choices, cached builds, cross builds and excluded profiles. | Compiler choice is preserved. | `check-clang-selection::check_exclusions` |
| linux-ci | Build Linux PR jobs, inspect compiler identification and PCH output, then run Qt. | Clang 23 uses PCH and GCC runs without PCH. | `check-clang-selection::check_compiler` |
| history | Run the trimming and persistence cases in sequence. | Later changes safely update preferences. | `tst_performance_preferences::loweringHistoryStatesTrimsOpenDocuments`, `tst_performance_preferences::historyStatesPersists` |
| serial | Inspect CTest properties and run parallel CTest. | All three entries run alone at unchanged deadlines. | `check-clang-selection::check_scheduling` |
