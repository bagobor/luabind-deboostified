// Copyright the luabind-deboostified contributors.
// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

// Regression tests for binding cases that broke with the move to C++17 or in
// the upstream sync: noexcept functions, container_policy, std::function by
// const reference, std::reference_wrapper, null aliasing shared_ptr values
// and dependency cycles.

#include "test.hpp"
#include <luabind/luabind.hpp>
#include <luabind/container_policy.hpp>
#include <luabind/dependency_policy.hpp>
#include <luabind/shared_ptr_converter.hpp>

#include <functional>
#include <memory>
#include <vector>

namespace {

	int noexcept_free() noexcept { return 7; }

	struct noexcept_members
	{
		int get() const noexcept { return 3; }
		int next() noexcept { return ++value; }
		int value = 0;
	};

	int sum(std::vector<int> const& values)
	{
		int total = 0;
		for(int v : values) total += v;
		return total;
	}

	std::vector<int> range(int n)
	{
		std::vector<int> result;
		for(int i = 1; i <= n; ++i) result.push_back(i);
		return result;
	}

	int call_by_const_ref(std::function<int(int)> const& f) { return f(20); }

	struct item
	{
		int value = 1;
	};

	std::shared_ptr<item> kept;
	void keep(std::shared_ptr<item> p) { kept = std::move(p); }
	std::shared_ptr<item> null_alias() { return std::shared_ptr<item>(kept, static_cast<item*>(nullptr)); }

	int alive = 0;

	struct child : counted_type<child>
	{
		child() { ++alive; }
		~child() { --alive; }
	};

	struct parent : counted_type<parent>
	{
		parent() { ++alive; }
		~parent() { --alive; }
		child* get_child() { return &c; }
		child c;
	};

	bool owner_destroyed = false;
	bool order_violated = false;

	struct owner
	{
		~owner() { owner_destroyed = true; }
	};

	struct user
	{
		~user() { if(owner_destroyed) order_violated = true; }
		void set_owner(owner*) {}
	};

} // namespace

COUNTER_GUARD(child);
COUNTER_GUARD(parent);

void test_main(lua_State* L)
{
	using namespace luabind;

	module(L)[
		def("noexcept_free", &noexcept_free),
		class_<noexcept_members>("noexcept_members")
			.def(constructor<>())
			.def("get", &noexcept_members::get)
			.def("next", &noexcept_members::next),
		def("sum", &sum, container_policy<1>()),
		def("range", &range, container_policy<0>()),
		def("call_by_const_ref", &call_by_const_ref),
		class_<item, no_bases, std::shared_ptr<item>>("item")
			.def(constructor<>())
			.def_readwrite("value", &item::value),
		def("keep", &keep),
		def("null_alias", &null_alias),
		class_<child>("child"),
		class_<owner>("owner").def(constructor<>()),
		class_<user>("user")
			.def(constructor<>())
			.def("set_owner", &user::set_owner, dependency_policy<1, 2>()),
		class_<parent>("parent")
			.def(constructor<>())
			.def("get_child", &parent::get_child, dependency_policy<0, 1>())
	];

	// C++17 makes noexcept part of the function type.
	DOSTRING(L,
		"assert(noexcept_free() == 7)\n"
		"local m = noexcept_members()\n"
		"assert(m:get() == 3)\n"
		"assert(m:next() == 1 and m:next() == 2)\n");

	// container_policy converts in both directions.
	DOSTRING(L,
		"assert(sum({1, 2, 3, 4}) == 10)\n"
		"assert(sum({}) == 0)\n"
		"local t = range(3)\n"
		"assert(#t == 3 and t[1] == 1 and t[3] == 3)\n");

	// A std::function parameter taken by const reference.
	DOSTRING(L,
		"assert(call_by_const_ref(function(x) return x + 1 end) == 21)\n");

	// An lvalue std::reference_wrapper exposes the referenced object.
	{
		item x;
		x.value = 42;
		auto ref = std::ref(x);
		object o(L, ref);
		TEST_CHECK(object_cast<item*>(o) == &x);
	}

	// A null shared_ptr that shares a Lua-backed control block is nil.
	DOSTRING(L,
		"keep(item())\n"
		"assert(null_alias() == nil)\n");
	kept.reset();

	// The patient outlives its nurse even when it was created after it and
	// both become garbage together. (Lua finalizes newer objects first.)
	DOSTRING(L,
		"do\n"
		"  local u = user()\n"
		"  local o = owner()\n"
		"  u:set_owner(o)\n"
		"end\n"
		"collectgarbage()\n"
		"collectgarbage()\n"
		"collectgarbage()\n");
	TEST_CHECK(owner_destroyed);
	TEST_CHECK(!order_violated);

	// A dependency added inside a coroutine that is collected before the
	// nurse: the dependency table must not be released through the dead
	// coroutine (ASan catches this).
	owner_destroyed = false;
	DOSTRING(L,
		"local function run()\n"
		"  local co = coroutine.create(function()\n"
		"    local u = user()\n"
		"    u:set_owner(owner())\n"
		"    held_user = u\n"
		"  end)\n"
		"  assert(coroutine.resume(co))\n"
		"end\n"
		"run()\n"
		"run = nil\n"
		"collectgarbage()\n"
		"collectgarbage()\n"
		"held_user = nil\n"
		"collectgarbage()\n"
		"collectgarbage()\n"
		"collectgarbage()\n");
	TEST_CHECK(owner_destroyed);
	TEST_CHECK(!order_violated);

	// The child keeps its parent alive while the child is reachable.
	DOSTRING(L,
		"held = parent():get_child()\n"
		"collectgarbage()\n"
		"collectgarbage()\n");
	TEST_CHECK(alive == 2);
	DOSTRING(L,
		"held = nil\n"
		"collectgarbage()\n"
		"collectgarbage()\n");
	TEST_CHECK(alive == 0);
}
