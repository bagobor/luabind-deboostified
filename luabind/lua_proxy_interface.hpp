#ifndef LUA_PROXY_INTERFACE_HPP_INCLUDED
#define LUA_PROXY_INTERFACE_HPP_INCLUDED

#include <luabind/lua_proxy.hpp>
#include <luabind/detail/call_function.hpp>
#include <luabind/detail/push_to_lua.hpp>
#include <ostream>
#include <string>

#if LUA_VERSION_NUM < 502
# define lua_compare(L, index1, index2, fn) fn(L, index1, index2)
# define LUA_OPEQ lua_equal
# define LUA_OPLT lua_lessthan
# define lua_rawlen lua_objlen
# define lua_pushglobaltable(L) lua_pushvalue(L, LUA_GLOBALSINDEX)
#endif

namespace luabind {

	namespace detail {

		// Converts the value at stack index 1 the way tostring() does and
		// returns it. Run through lua_pcall: a __tostring metamethod may raise
		// an error, which must not longjmp through C++ frames.
		inline int to_display_string_protected(lua_State* L)
		{
#if LUA_VERSION_NUM >= 502
			luaL_tolstring(L, 1, NULL);
#else
			if(!luaL_callmeta(L, 1, "__tostring")) {
				switch(lua_type(L, 1)) {
				case LUA_TNUMBER:
				case LUA_TSTRING:  lua_pushvalue(L, 1); break;
				case LUA_TBOOLEAN: lua_pushstring(L, lua_toboolean(L, 1) ? "true" : "false"); break;
				case LUA_TNIL:     lua_pushliteral(L, "nil"); break;
				default:           lua_pushfstring(L, "%s: %p", luaL_typename(L, 1), lua_topointer(L, 1)); break;
				}
			}
#endif
			// Lua 5.1 and 5.2 accept any value from __tostring.
			if(!lua_isstring(L, -1)) {
				return luaL_error(L, "'__tostring' must return a string");
			}
			return 1;
		}

		// The value at index as Lua's tostring() would show it. lua_tostring()
		// alone returns NULL for tables, functions, booleans and userdata.
		// If __tostring fails, the result describes the error instead.
		inline std::string to_display_string(lua_State* L, int index)
		{
			int const abs = index < 0 ? lua_gettop(L) + index + 1 : index;
			lua_pushcfunction(L, &to_display_string_protected);
			lua_pushvalue(L, abs);
			bool const ok = lua_pcall(L, 1, 1, 0) == 0;
			std::size_t len = 0;
			char const* p = lua_tolstring(L, -1, &len);
			std::string result(p ? p : "", p ? len : 0);
			lua_pop(L, 1);
			if(!ok) {
				result = "(error in __tostring: " + (p ? result : std::string("non-string error")) + ")";
			}
			return result;
		}

	} // namespace detail

	namespace adl {

		template <class T>
		class lua_proxy_interface;

		namespace check_object_interface
		{
			template <class T>
			std::true_type  check(lua_proxy_interface<T>*);
			std::false_type check(void*);
		} // namespace is_object_interface_aux

		template <class T>
		struct is_object_interface : public decltype(check_object_interface::check((remove_const_reference_t<T>*)nullptr))
		{};

		template <class R, class T, class U>
		struct enable_binary
			: std::enable_if< is_object_interface<T>::value || is_object_interface<U>::value, R >
		{};

		template<class T, class U>
		int binary_interpreter(lua_State*& L, T const& lhs, U const& rhs, std::true_type, std::true_type)
		{
			L = lua_proxy_traits<T>::interpreter(lhs);
			lua_State* L2 = lua_proxy_traits<U>::interpreter(rhs);

			// you are comparing objects with different interpreters
			// that's not allowed.
			assert(L == L2 || L == 0 || L2 == 0);

			// if the two objects we compare have different interpreters
			// then they

			if(L != L2) return -1;
			if(L == 0) return 1;
			return 0;
		}

		template<class T, class U>
		int binary_interpreter(lua_State*& L, T const& x, U const&, std::true_type, std::false_type)
		{
			L = lua_proxy_traits<T>::interpreter(x);
			return 0;
		}

		template<class T, class U>
		int binary_interpreter(lua_State*& L, T const&, U const& x, std::false_type, std::true_type)
		{
			L = lua_proxy_traits<U>::interpreter(x);
			return 0;
		}

		template<class T, class U>
		int binary_interpreter(lua_State*& L, T const& x, U const& y)
		{
			return binary_interpreter(L, x, y, is_lua_proxy_type<T>(), is_lua_proxy_type<U>());
		}

		template<class LHS, class RHS>
		typename enable_binary<bool, LHS, RHS>::type
			operator==(LHS&& lhs, RHS&& rhs)
		{
			lua_State* L = 0;
			switch(binary_interpreter(L, lhs, rhs)) {
			case  1: return true;
			case-1: return false;
			}
			assert(L);
			detail::stack_pop pop1(L, 1);
			detail::push_to_lua(L, std::forward<LHS>(lhs));
			detail::stack_pop pop2(L, 1);
			detail::push_to_lua(L, std::forward<RHS>(rhs));
			return lua_compare(L, -1, -2, LUA_OPEQ) != 0;
		}

		template<class LHS, class RHS>
		typename enable_binary<bool, LHS, RHS>::type
			operator<(LHS&& lhs, RHS&& rhs)
		{
			lua_State* L = 0;
			switch(binary_interpreter(L, lhs, rhs)) {
			case  1: return true;
			case-1: return false;
			}
			assert(L);
			detail::stack_pop pop1(L, 1);
			detail::push_to_lua(L, std::forward<LHS>(lhs));
			detail::stack_pop pop2(L, 1);
			detail::push_to_lua(L, std::forward<RHS>(rhs));
			return lua_compare(L, -1, -2, LUA_OPLT) != 0;
		}

		template<class ValueWrapper>
		std::ostream& operator<<(std::ostream& os, lua_proxy_interface<ValueWrapper> const& v)
		{
			using namespace luabind;
			lua_State* interpreter = lua_proxy_traits<ValueWrapper>::interpreter(
				static_cast<ValueWrapper const&>(v));
			detail::stack_pop pop(interpreter, 1);
			lua_proxy_traits<ValueWrapper>::unwrap(interpreter, static_cast<ValueWrapper const&>(v));
			return os << detail::to_display_string(interpreter, -1);
		}


		template<class LHS, class RHS>
		typename enable_binary<bool, LHS, RHS>::type
			operator>(LHS const& lhs, RHS const& rhs)
		{
			return !(lhs < rhs || lhs == rhs);
		}

		template<class LHS, class RHS>
		typename enable_binary<bool, LHS, RHS>::type
			operator<=(LHS const& lhs, RHS const& rhs)
		{
			return lhs < rhs || lhs == rhs;
		}

		template<class LHS, class RHS>
		typename enable_binary<bool, LHS, RHS>::type
			operator>=(LHS const& lhs, RHS const& rhs)
		{
			return !(lhs < rhs);
		}

		template<class LHS, class RHS>
		typename enable_binary<bool, LHS, RHS>::type
			operator!=(LHS const& lhs, RHS const& rhs)
		{
			return !(lhs == rhs);
		}

		template<class Derived>
		class lua_proxy_interface
		{
		public:
			~lua_proxy_interface() {}

			// defined in luabind/detail/object.hpp
			template<typename... Args>
			object operator()(Args&&... args);

			// defined in luabind/detail/object.hpp
			template<typename PolicyList, typename... Args>
			object call(Args&&... args);

			explicit operator bool() const
			{
				lua_State* L = lua_proxy_traits<Derived>::interpreter(derived());
				if(!L) return 0;
				lua_proxy_traits<Derived>::unwrap(L, derived());
				detail::stack_pop pop(L, 1);
				return lua_toboolean(L, -1) == 1;
			}

		private:
			Derived& derived() { return *static_cast<Derived*>(this); }
			Derived const& derived() const { return *static_cast<Derived const*>(this); }
		};

	}

	template<class ValueWrapper>
	std::string to_string(adl::lua_proxy_interface<ValueWrapper> const& v)
	{
		using namespace luabind;
		lua_State* interpreter = lua_proxy_traits<ValueWrapper>::interpreter(static_cast<ValueWrapper const&>(v));
		detail::stack_pop pop(interpreter, 1);
		lua_proxy_traits<ValueWrapper>::unwrap(interpreter, static_cast<ValueWrapper const&>(v));
		return detail::to_display_string(interpreter, -1);
	}

	namespace detail
	{
		template<class T, class ValueWrapper, class Policies, class ErrorPolicy, class ReturnType >
		ReturnType object_cast_aux(ValueWrapper const& value_wrapper, T*, Policies*, ErrorPolicy error_policy, ReturnType*)
		{
			lua_State* interpreter = lua_proxy_traits<ValueWrapper>::interpreter(value_wrapper);

#ifndef LUABIND_NO_ERROR_CHECKING
			if(!interpreter)
				return error_policy.handle_error(interpreter, typeid(void));
#endif
			lua_proxy_traits<ValueWrapper>::unwrap(interpreter, value_wrapper);
			detail::stack_pop pop(interpreter, 1);
			specialized_converter_policy_n<0, Policies, T, lua_to_cpp> cv;

			if(cv.match(interpreter, decorate_type_t<T>(), -1) < 0) {
				return error_policy.handle_error(interpreter, typeid(T));
			}
			return cv.to_cpp(interpreter, decorate_type_t<T>(), -1);
		}

		template<class T>
		struct throw_error_policy
		{
			T handle_error(lua_State* interpreter, type_id const& type_info)
			{
#ifndef LUABIND_NO_EXCEPTIONS
				throw cast_failed(interpreter, type_info);
#else
				// same reporting as a failed call_function result
				cast_error<T>(interpreter);
				(void)type_info;
				return failed_call_result<T>();
#endif
			}
		};

		template<class T>
		struct nothrow_error_policy
		{
			nothrow_error_policy(T rhs) : value(rhs) {}

			T handle_error(lua_State*, type_id const&)
			{
				return value;
			}
		private:
			T value;
		};
	} // namespace detail

	template<class T, class ValueWrapper> inline
		T object_cast(ValueWrapper const& value_wrapper)
	{
		return detail::object_cast_aux(value_wrapper, (T*)0, (no_policies*)0, detail::throw_error_policy<T>(), (T*)0);
	}

	template<class T, class ValueWrapper, class Policies> inline
		T object_cast(ValueWrapper const& value_wrapper, Policies const&)
	{
		return detail::object_cast_aux(value_wrapper, (T*)0, (Policies*)0, detail::throw_error_policy<T>(), (T*)0);
	}

	template<typename T, typename ValueWrapper, typename ReturnValue> inline
		ReturnValue object_cast_nothrow(ValueWrapper const& value_wrapper, ReturnValue default_value)
	{
		return detail::object_cast_aux(value_wrapper, (T*)0, (no_policies*)0, detail::nothrow_error_policy<ReturnValue>(default_value), (ReturnValue*)0);
	}

	template<typename T, typename ValueWrapper, typename Policies, typename ReturnValue> inline
		ReturnValue object_cast_nothrow(ValueWrapper const& value_wrapper, Policies const&, ReturnValue default_value)
	{
		return detail::object_cast_aux(value_wrapper, (T*)0, (Policies*)0, detail::nothrow_error_policy<ReturnValue>(default_value), (ReturnValue*)0);
	}

	template <class ValueWrapper>
	inline lua_CFunction tocfunction(ValueWrapper const& value)
	{
		lua_State* interpreter = lua_proxy_traits<ValueWrapper>::interpreter(value);
		lua_proxy_traits<ValueWrapper>::unwrap(interpreter, value);
		detail::stack_pop pop(interpreter, 1);
		return lua_tocfunction(interpreter, -1);
	}

	template <class T, class ValueWrapper>
	inline T* touserdata(ValueWrapper const& value)
	{
		lua_State* interpreter = lua_proxy_traits<ValueWrapper>::interpreter(value);

		lua_proxy_traits<ValueWrapper>::unwrap(interpreter, value);
		detail::stack_pop pop(interpreter, 1);
		return static_cast<T*>(lua_touserdata(interpreter, -1));
	}

}

#if LUA_VERSION_NUM < 502
# undef lua_compare
# undef LUA_OPEQ
# undef LUA_OPLT
# undef lua_rawlen
# undef lua_pushglobaltable
#endif

#endif

