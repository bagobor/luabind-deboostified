// Copyright the luabind-deboostified contributors.
// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

// Regression tests for error and edge paths: messages that must survive the
// trip back to Lua, values that are not strings, and coroutine results.

#include "test.hpp"
#include <luabind/luabind.hpp>

#include <sstream>
#include <string>

namespace {

	lua_State* state = nullptr;

	struct C {};

	void calls_failing_lua()
	{
		luabind::call_function<void>(state, "fails");
	}

	template <int N> void overloaded(int) {}

} // namespace

void test_main(lua_State* L)
{
	using namespace luabind;
	state = L;

	module(L)[
		class_<C>("C").def(constructor<>()),
		def("calls_failing_lua", &calls_failing_lua),
		def("overloaded", &overloaded<0>), def("overloaded", &overloaded<1>),
		def("overloaded", &overloaded<2>), def("overloaded", &overloaded<3>),
		def("overloaded", &overloaded<4>), def("overloaded", &overloaded<5>),
		def("overloaded", &overloaded<6>), def("overloaded", &overloaded<7>),
		def("overloaded", &overloaded<8>), def("overloaded", &overloaded<9>),
		def("overloaded", &overloaded<10>), def("overloaded", &overloaded<11>)
	];

	// A Lua error raised inside a call from a bound function reaches the
	// outer pcall with its message, not with whatever was left on the stack.
	DOSTRING(L,
		"function fails() error('boom from lua', 0) end\n"
		"local ok, msg = pcall(calls_failing_lua)\n"
		"assert(not ok)\n"
		"assert(tostring(msg):find('boom from lua'), tostring(msg))\n");

	// Indexing a class with a key that is not a string gives nil.
	DOSTRING(L,
		"assert(C[{}] == nil)\n"
		"assert(C[1] == nil)\n"
		"assert(C[true] == nil)\n");

	// More equally good overloads than the candidate list holds: the error
	// lists the first ones and counts the rest.
	DOSTRING(L,
		"local ok, msg = pcall(overloaded, 1)\n"
		"assert(not ok)\n"
		"assert(msg:find('Ambiguous'), msg)\n"
		"assert(msg:find('and 2 more'), msg)\n");

	// to_string and operator<< show any value the way tostring() does.
	DOSTRING(L,
		"t = {}\n"
		"b = true\n"
		"n = 42\n"
		"s = 'text'\n");
	object globals_table = globals(L);
	TEST_CHECK(to_string(globals_table["t"]).rfind("table", 0) == 0);
	TEST_CHECK(to_string(globals_table["b"]) == "true");
	TEST_CHECK(to_string(globals_table["n"]) == "42");
	TEST_CHECK(to_string(globals_table["s"]) == "text");
	TEST_CHECK(to_string(globals_table["missing"]) == "nil");
	{
		std::ostringstream out;
		out << object(globals_table["t"]) << ' ' << object(globals_table["b"]);
		TEST_CHECK(out.str().rfind("table", 0) == 0);
		TEST_CHECK(out.str().find(" true") != std::string::npos);
	}

	// A __tostring that raises an error does not escape into C++.
	DOSTRING(L,
		"bad = setmetatable({}, { __tostring = function() error('no text', 0) end })\n"
		"odd = setmetatable({}, { __tostring = function() return {} end })\n");
	{
		int const top = lua_gettop(L);
		std::string const bad = to_string(globals_table["bad"]);
		TEST_CHECK(bad.find("error in __tostring") != std::string::npos);
		TEST_CHECK(bad.find("no text") != std::string::npos);
		TEST_CHECK(to_string(globals_table["odd"]).find("error in __tostring") != std::string::npos);
		std::ostringstream out;
		out << object(globals_table["bad"]);
		TEST_CHECK(out.str() == bad);
		TEST_CHECK(lua_gettop(L) == top);
	}

	// A coroutine that yields several values returns the first one, and the
	// thread keeps just that value, as lua_pcall would.
	DOSTRING(L,
		"function yields_three() coroutine.yield(1, 2, 3) end\n"
		"function returns_three() return 7, 8, 9 end\n");
	{
		lua_State* thread = lua_newthread(L);
		TEST_CHECK(resume_function<int>(thread, "yields_three") == 1);
		TEST_CHECK(lua_gettop(thread) == 0);
		lua_pop(L, 1);
	}
	{
		lua_State* thread = lua_newthread(L);
		TEST_CHECK(resume_function<int>(thread, "returns_three") == 7);
		TEST_CHECK(lua_gettop(thread) == 0);
		lua_pop(L, 1);
	}
}
