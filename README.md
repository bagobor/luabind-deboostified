luabind
=======

[![CI](https://github.com/bagobor/luabind-deboostified/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/bagobor/luabind-deboostified/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![Lua 5.1–5.5](https://img.shields.io/badge/Lua-5.1%20%7C%205.2%20%7C%205.3%20%7C%205.4%20%7C%205.5-2C2D72.svg?logo=lua)](https://www.lua.org/)
[![LuaJIT 2.1](https://img.shields.io/badge/LuaJIT-2.1-2C2D72.svg)](https://luajit.org/)
[![Platforms](https://img.shields.io/badge/platforms-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey.svg)](#supported-lua-versions)

Requires a C++17 compiler and CMake 3.10 or newer.

## Supported Lua versions

Every Lua below is built from source in CI and runs the full test suite on each
platform, both with C++ exceptions (47 tests) and in the default no-exceptions
mode. ✅ = all tests pass (checked 2026-12-01).

| Implementation | Version tested | Linux (GCC, Clang) | macOS (Apple Clang) | Windows (MSVC) |
|---|---|:-:|:-:|:-:|
| PUC Lua 5.1 | 5.1.5 | ✅ | ✅ | ✅ |
| PUC Lua 5.2 | 5.2.4 | ✅ | ✅ | ✅ |
| PUC Lua 5.3 | 5.3.6 | ✅ | ✅ | ✅ |
| PUC Lua 5.4 | 5.4.9 | ✅ | ✅ | ✅ |
| PUC Lua 5.5 | 5.5.1 | ✅ | ✅ | ✅ |
| LuaJIT | 2.1 (rolling, `v2.1` branch) | ✅ | ✅ | ✅ |

CI also builds on Linux with Clang (`-Wall -Wextra`, no warnings), runs the
suite under AddressSanitizer and UndefinedBehaviorSanitizer, and compiles every
public header on its own. Other 5.x patch releases are expected to behave the
same. LuaJIT is used through its Lua 5.1 API.

To build against your own Lua, point CMake at it:

    cmake -S . -B build -DLUA_INCLUDE_DIR=<dir with lua.h> -DLUA_LIBRARY=<lua library>

`ci/install-lua.sh <5.x.y | luajit> <dir>` downloads and builds any of the
versions above, and `ci/build-and-test.sh` runs the tests in both modes.

## Error handling

This fork builds with `LUABIND_NO_EXCEPTIONS` by default: a failed call into Lua is
reported through `luabind::set_error_callback()` / `set_cast_failed_callback()` (or
printed to stderr when no callback is set) and returns a value-initialized result,
so the host keeps running, for example after reloading a broken script. A C++
exception thrown by a bound function is turned into a Lua error. To use C++
exceptions instead, configure with `-DLUABIND_NO_EXCEPTIONS=OFF`, or define
`LUABIND_USE_EXCEPTIONS` for the library and every file that includes luabind.
Most of the test suite needs exceptions; the default build runs `test_no_exceptions`.

## About this fork

Create Lua bindings for your C++ code easily - my improvements
- Variadic templates.
- Got rid of the arrays created in invoke.
- All boost removed.
- No backward compatibility to any old or faulty (MS) compilers.
- This is 24mb of Intellisense db versus close to 90mb with original luabind, also Intellisense is not crippled by boost preprocessor usage.

**Important**: This is not drop in replacable.
- The template parameters to class class_ work a bit differently to the original (Wrapper and Holder have a specific index, if you don't want one of them, use null_type and/or no_bases)
- The policies are not implemented as functions with a wrapped integer argument, they're aliases to policy lists containing exactly the one respective policy
- The error callback is no longer the function that is pushed as pcall's error handler, but is instead called to push the error handler onto the stack
- Exceptions thrown by luabind will now carry the error message, it no longer has to be pulled from the lua stack separately
- Since the requirement to Boost.Optional has been dropped, object_cast_nothrow now has a mandatory default argument that is returned when the cast failed. Use boost::optional<T>() for that to get the old behavior
