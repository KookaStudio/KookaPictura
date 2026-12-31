## ADDED Requirements

### Requirement: Prefer Clang 23 for optimized Linux development
A fresh native Linux single-configuration development build with testing enabled and Release or RelWithDebInfo (the default) SHALL prefer clang++-23 then clang++ reporting Clang major 23. It SHALL preserve explicit choices and normal compiler discovery outside this scope.

#### Scenario: Eligible default [clang23]
- **WHEN** a matching versioned or unversioned driver is available on PATH
- **THEN** CMake selects the first matching driver and passes it to Cargo for C++ bridge compilation

#### Scenario: Missing or mismatched compiler [fallback]
- **WHEN** neither driver reports Clang major 23 successfully
- **THEN** normal CMake compiler discovery proceeds

#### Scenario: Preserve the build configuration [preserve]
- **WHEN** a compiler or toolchain is provided, the build is cached, or the platform, target, generator or profile falls outside this scope
- **THEN** the preference leaves compiler selection alone

### Requirement: Exercise both Linux compiler configurations
Linux PR CI SHALL build and run the Qt tests with default Clang 23 and PCH enabled alongside explicit GCC without PCH, keeping compiler build caches separate.

#### Scenario: PR compiler coverage [linux-ci]
- **WHEN** Linux PR jobs configure and build the application
- **THEN** CI checks Clang 23 and PCH use on the default path and retains GCC coverage without PCH
