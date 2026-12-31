# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| history | Run the trimming and persistence cases in sequence. | Later changes safely update preferences. | `tst_performance_preferences::loweringHistoryStatesTrimsOpenDocuments`, `tst_performance_preferences::historyStatesPersists` |
| serial | Inspect CTest properties and run parallel CTest. | All three entries run alone at unchanged deadlines. | `qt_test_timings::check_scheduling` |
