#pragma once

#include <cstring>

namespace pictura::selftest {
inline constexpr const char* kLegacySuite = "core";

struct CheckSpec {
    const char* name;
    const char* suite;
};

#define PICTURA_SELFTEST_CHECKS \
    PICTURA_SELFTEST_CHECK("fresh_white", kLegacySuite) \
    PICTURA_SELFTEST_CHECK("gpu_blank", kLegacySuite) \
    PICTURA_SELFTEST_CHECK("layered_distinct", kLegacySuite) \
    PICTURA_SELFTEST_CHECK("null_image", kLegacySuite) \
    PICTURA_SELFTEST_CHECK("platform_headless", kLegacySuite) \
    PICTURA_SELFTEST_CHECK("profile_open", kLegacySuite) \
    PICTURA_SELFTEST_CHECK("state_home_temp_dir", kLegacySuite) \
    PICTURA_SELFTEST_CHECK("tl", kLegacySuite) \

inline constexpr CheckSpec kChecks[] = {
#define PICTURA_SELFTEST_CHECK(name, suite) {name, suite},
PICTURA_SELFTEST_CHECKS
#undef PICTURA_SELFTEST_CHECK
};
#undef PICTURA_SELFTEST_CHECKS

inline const char* suiteForCheck(const char* name) {
    for (const CheckSpec& check : kChecks) {
        if (std::strcmp(check.name, name) == 0) {
            return check.suite;
        }
    }
    return kLegacySuite;
}

}  // namespace pictura::selftest
