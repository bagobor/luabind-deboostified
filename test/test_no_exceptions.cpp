// Copyright the luabind-deboostified contributors.
// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

// Error reporting when luabind is built with LUABIND_NO_EXCEPTIONS (the
// default in this fork): a failed call into Lua is reported through the
// error callbacks, returns a value-initialized result, and leaves the Lua
// stack balanced so the host can carry on (for example after reloading a
// broken script).

#include "test.hpp"
#include <luabind/luabind.hpp>
#include <luabind/shared_ptr_converter.hpp>

#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>

#ifndef LUABIND_NO_EXCEPTIONS
#error "test_no_exceptions is only built when LUABIND_NO_EXCEPTIONS is on"
#endif

namespace {

	int error_calls = 0;
	int cast_failed_calls = 0;
	std::string last_error;

	void on_error(lua_State* L)
	{
		++error_calls;
		const char* message = lua_tostring(L, -1);
		last_error = message ? message : "";
	}

	// An error callback may take the error object off the stack itself.
	void on_error_pop(lua_State* L)
	{
		++error_calls;
		lua_pop(L, 1);
	}

	void on_cast_failed(lua_State*, luabind::type_id const&)
	{
		++cast_failed_calls;
	}

	void run(lua_State* L, char const* code)
	{
		if(luaL_loadbuffer(L, code, std::strlen(code), code) || lua_pcall(L, 0, 0, 0)) {
			TEST_ERROR(lua_tostring(L, -1));
			lua_pop(L, 1);
		}
	}

	struct item {};

	std::shared_ptr<item> no_item()
	{
		return {};
	}

	void throws_std()
	{
		throw std::runtime_error("thrown from C++");
	}

	void throws_other()
	{
		throw 42;
	}

} // namespace

void test_main(lua_State* L)
{
	using namespace luabind;

	module(L)[
		class_<item, no_bases, std::shared_ptr<item>>("item"),
		def("no_item", &no_item),
		def("throws_std", &throws_std),
		def("throws_other", &throws_other)
	];

	run(L,
		"function fails() error('boom') end\n"
		"function returns_string() return 'not a number' end\n"
		"function returns_number() return 42 end\n"
		"function count_args(...) return select('#', ...) end\n"
		"function is_nil(x) return x == nil end\n");

	set_error_callback(&on_error);
	set_cast_failed_callback(&on_cast_failed);

	int const top = lua_gettop(L);

	// A Lua error returns a value-initialized result through the error callback.
	TEST_CHECK(call_function<int>(L, "fails") == 0);
	TEST_CHECK(error_calls == 1);
	TEST_CHECK(last_error.find("boom") != std::string::npos);
	TEST_CHECK(lua_gettop(L) == top);

	TEST_CHECK(call_function<std::string>(L, "fails").empty());
	TEST_CHECK(error_calls == 2);
	TEST_CHECK(lua_gettop(L) == top);

	call_function<void>(L, "fails");
	TEST_CHECK(error_calls == 3);
	TEST_CHECK(lua_gettop(L) == top);

	// A result that cannot be converted goes through the cast-failed callback.
	TEST_CHECK(call_function<int>(L, "returns_string") == 0);
	TEST_CHECK(cast_failed_calls == 1);
	TEST_CHECK(error_calls == 3);
	TEST_CHECK(lua_gettop(L) == top);

	// The same works through luabind::object.
	object fails = globals(L)["fails"];
	TEST_CHECK(call_function<int>(fails) == 0);
	TEST_CHECK(error_calls == 4);
	TEST_CHECK(lua_gettop(L) == top);

	// Successful calls are unaffected.
	TEST_CHECK(call_function<int>(L, "returns_number") == 42);
	TEST_CHECK(error_calls == 4);
	TEST_CHECK(cast_failed_calls == 1);

	// A null shared_ptr reaches Lua as nil, both as an argument and as the
	// result of a bound function, and keeps the value count intact.
	TEST_CHECK(call_function<int>(L, "count_args", std::shared_ptr<item>(), 1) == 2);
	TEST_CHECK(call_function<bool>(L, "is_nil", std::shared_ptr<item>()));
	run(L,
		"assert(select('#', no_item()) == 1)\n"
		"assert(no_item() == nil)\n");
	TEST_CHECK(lua_gettop(L) == top);

	// A C++ exception from a bound function becomes a Lua error instead of
	// unwinding through Lua's frames.
	run(L,
		"for i = 1, 500 do\n"
		"  local ok, msg = pcall(throws_std)\n"
		"  assert(not ok and msg:find('thrown from C%+%+'), msg)\n"
		"  ok, msg = pcall(throws_other)\n"
		"  assert(not ok and msg:find('unknown C%+%+ exception'), msg)\n"
		"end\n");
	TEST_CHECK(lua_gettop(L) == top);

	// A failed object_cast reports through the cast-failed callback and
	// returns a value-initialized result instead of terminating.
	run(L, "not_a_number = {}\n");
	TEST_CHECK(object_cast<int>(globals(L)["not_a_number"]) == 0);
	TEST_CHECK(cast_failed_calls == 2);
	TEST_CHECK(lua_gettop(L) == top);

	// The caller's stack stays intact when the error callback pops the error
	// object, for calls with and without a result.
	set_error_callback(&on_error_pop);
	lua_pushliteral(L, "caller's value");
	TEST_CHECK(call_function<int>(L, "fails") == 0);
	call_function<void>(L, "fails");
	TEST_CHECK(call_function<int>(fails) == 0);
	TEST_CHECK(error_calls == 7);
	TEST_CHECK(lua_gettop(L) == top + 1);
	TEST_CHECK(lua_isstring(L, -1) && std::strcmp(lua_tostring(L, -1), "caller's value") == 0);
	lua_pop(L, 1);
	set_error_callback(&on_error);

	// Without callbacks the error is printed to stderr; the call still returns.
	set_error_callback(nullptr);
	set_cast_failed_callback(nullptr);
	TEST_CHECK(call_function<int>(L, "fails") == 0);
	TEST_CHECK(call_function<int>(L, "returns_string") == 0);
	TEST_CHECK(error_calls == 7);
	TEST_CHECK(cast_failed_calls == 2);
	TEST_CHECK(lua_gettop(L) == top);
}
