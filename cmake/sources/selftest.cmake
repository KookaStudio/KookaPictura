# Application entry point and self-test sources for pictura.
# Included from the root CMakeLists.txt; keep paths explicit (no globbing).
list(APPEND PICTURA_SELF_TEST_SOURCES
    crates/pictura-app/cpp/main.cpp
    crates/pictura-app/cpp/selftest.cpp
    crates/pictura-app/cpp/selftest.h
    crates/pictura-app/cpp/selftest_paint_fixture.h
    crates/pictura-app/cpp/selftest_report.cpp
    crates/pictura-app/cpp/selftest_report.h
    crates/pictura-app/cpp/selftest_codes.h
    crates/pictura-app/cpp/selftest_checks.h
    crates/pictura-app/cpp/selftest_fixture.h
    crates/pictura-app/cpp/selftest_run.cpp
    crates/pictura-app/cpp/selftest_run.h
)
