// Copyright Christian Neumüller 2013. Use, modification and distribution is
// subject to the Boost Software License, Version 1.0. (See accompanying
// file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUABIND_FUNCTION_CONVERTER_HPP_INCLUDED
#define LUABIND_FUNCTION_CONVERTER_HPP_INCLUDED
#include <functional>
#include <luabind/detail/deduce_signature.hpp>
#include <luabind/detail/conversion_policies/conversion_base.hpp>
#include <luabind/make_function.hpp>
#include <luabind/detail/call_function.hpp>

namespace luabind {

	// make_function.hpp includes this header indirectly (through object.hpp),
	// so make_function may not be declared yet when this header is parsed.
	template <class F>
	object make_function(lua_State* L, F f);

	template <typename R = object>
	struct function
	{
		using result_type = R;

		function(luabind::object const& obj)
			: m_func(obj)
		{
		}

		template< typename... Args>
		R operator() (Args&&... args)
		{
			return call_function<R>(m_func, std::forward<Args>(args)...);
		}

		bool is_valid() const { return m_func.is_valid(); }

	private:
		object m_func;
	};

	namespace detail {

		template< typename T >
		struct is_function : public std::false_type {};

		template< typename T >
		struct is_function< std::function< T > > : public std::true_type {};

	}

	template< typename R, typename... Args, typename WrappedType >
	struct deduce_signature <std::function< R(Args...) >, WrappedType >
	{
		using type = meta::type_list< R, Args... >;
	};


	template <typename F>
	struct default_converter<F, typename std::enable_if<detail::is_function<remove_const_reference_t<F>>::value>::type>
	{
		using is_native = std::true_type;

		enum { consumed_args = 1 };

		template <class U>
		void converter_postcall(lua_State*, U const&, int)
		{}

		template <class U>
		static int match(lua_State* L, U, int index)
		{
			if(lua_type(L, index) == LUA_TFUNCTION)
				return 0;
			if(luaL_getmetafield(L, index, "__call")) {
				lua_pop(L, 1);
				return 1;
			}
			return no_match;
		}

		// F may be std::function<...> const&: return an owned value, which
		// the call binds to the const reference parameter.
		using function_type = remove_const_reference_t<F>;

		template <class U>
		function_type to_cpp(lua_State* L, U, int index)
		{
			static_assert(!std::is_lvalue_reference<F>::value || std::is_const<std::remove_reference_t<F>>::value,
				"a function taking std::function by non-const reference cannot be called from Lua; "
				"take it by value or by const reference");
			return function<typename function_type::result_type>(object(from_stack(L, index)));
		}

		void to_lua(lua_State* L, F value)
		{
			make_function(L, value).push(L);
		}
	};

} // namespace luabind


#endif // LUABIND_FUNCTION_CONVERTER_HPP_INCLUDED

