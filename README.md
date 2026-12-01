luabind
=======
Requires a C++17 compiler (tested with Apple Clang 21) and Lua 5.1, 5.2, 5.3 or 5.4
(tested with 5.1.5, 5.3.6 and 5.4.7).

This fork builds with `LUABIND_NO_EXCEPTIONS` by default: a failed call into Lua is
reported through `luabind::set_error_callback()` / `set_cast_failed_callback()` (or
printed to stderr when no callback is set) and returns a value-initialized result,
so the host keeps running, for example after reloading a broken script. To use C++
exceptions instead, configure with `-DLUABIND_NO_EXCEPTIONS=OFF`, or define
`LUABIND_USE_EXCEPTIONS` for the library and every file that includes luabind.
Most of the test suite needs exceptions; the default build runs `test_no_exceptions`.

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
