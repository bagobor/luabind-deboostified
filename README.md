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

## Performance

### This fork vs the base repository

The benchmark calls from C++ into a Lua function that calls back into a bound
C++ function, `int simple_math(int)`: **cached** keeps the function in a
`luabind::object` (`call_function<int>(f, 42)`), **lookup** fetches the global
by name on every call (`call_function<int>(L, "simple_math", 42)`). Median ns
per call, lower is better:

| | Lua 5.4.9 cached | Lua 5.4.9 lookup | Lua 5.5.1 cached | Lua 5.5.1 lookup |
|---|---:|---:|---:|---:|
| [decimad/luabind-deboostified](https://github.com/decimad/luabind-deboostified) (base, `87897cf`) | 21.1 | 22.9 | 20.0 | 23.2 |
| this fork, default (no exceptions) | 20.0 | 23.6 | 19.0 | 21.1 |
| this fork, with C++ exceptions | 20.1 | 23.6 | 18.9 | 22.1 |
| hand-written `lua_pcall`, for reference | 16.3 | | 15.6 | |

The fork is about 5% faster on cached calls. Looked up by name it is 9% faster
on Lua 5.5.1, and 3% slower on Lua 5.4.9, although that path runs the same code
plus the speed-up; the difference repeats across runs and is most likely code
layout. Both error modes cost the same on a call that succeeds.

Measured with
[cpp2lua-buindings-battle](https://github.com/bagobor/cpp2lua-buindings-battle)
on an Apple M5 (macOS 27, Apple clang 21, `-O3`), fork master `b1cc29f`; each
binding ran 8 to 10 times in turn and the table shows the median. The base no
longer compiles with current compilers, so it was built with three compile-only
fixes (a missing include, a call to a `detail::push` that no longer exists, a template
specialization in the wrong namespace) and the benchmark's `lua_resume` patch
for Lua 5.4+.

### Build settings

Most of a call is spent in Lua's own API functions (`lua_gettop`, `lua_pcall`,
`lua_tointeger`, ...), so how Lua and your program are built matters more than
anything luabind can do. Speed-ups over a plain `-O3` build, for the whole
program including Lua (Lua 5.4.9):

| Build | `call_function` on a cached function | looked up by name | hand-written `lua_pcall` |
|---|---:|---:|---:|
| Link-time optimization (thin LTO) | −18% | −22 to −25% | −17% |
| Profile-guided optimization | −21% | −29% | −13% |
| LTO and PGO together | −34% (20.0 → 13.2 ns) | −44 to −47% (23.5 → 13.1 ns) | −28% (16.1 → 11.7 ns) |

- **LTO** lets the compiler inline Lua's API into luabind's call paths. Build Lua
  with LTO as well, from source or as part of your project; linking a prebuilt
  Lua library loses most of the gain. With CMake:
  `-DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON` on every target, Lua included.
- **PGO** helps luabind more than hand-written code, bringing it within about
  1.5 ns of `lua_pcall` together with LTO. The numbers above come from a profile
  of the benchmark itself, so they are a best case; train on your own workload.
  With Clang: build with `-fprofile-instr-generate`, run, merge the profile with
  `llvm-profdata merge -o app.profdata *.profraw`, then rebuild with
  `-fprofile-instr-use=app.profdata`. GCC uses `-fprofile-generate` and
  `-fprofile-use`.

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
