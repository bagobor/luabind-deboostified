// Copyright (c) 2003 Daniel Wallin and Arvid Norberg

// Permission is hereby granted, free of charge, to any person obtaining a
// copy of this software and associated documentation files (the "Software"),
// to deal in the Software without restriction, including without limitation
// the rights to use, copy, modify, merge, publish, distribute, sublicense,
// and/or sell copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following conditions:

// The above copyright notice and this permission notice shall be included
// in all copies or substantial portions of the Software.

// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF
// ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED
// TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
// PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT
// SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR
// ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
// ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE
// OR OTHER DEALINGS IN THE SOFTWARE.

#ifndef LUABIND_CALL_SHARED_HPP_INCLUDED
#define LUABIND_CALL_SHARED_HPP_INCLUDED
#include <cassert>
#include <cstdio>
#include <exception>
#include <type_traits>

#include <luabind/lua_include.hpp>
#include <luabind/error.hpp>

namespace luabind {
	namespace detail {

		// Called when lua_pcall (or the user pcall callback) reported an error;
		// the error message is on top of the stack. With exceptions this
		// throws luabind::error. Without exceptions it reports the error
		// through the callback set by set_error_callback(), or prints it to
		// stderr when none is set, and returns so the caller can recover
		// (useful for live script reloading).
		inline void call_error(lua_State* L)
		{
#ifndef LUABIND_NO_EXCEPTIONS
			throw luabind::error(L);
#else
			if(error_callback_fun e = get_error_callback()) {
				e(L);
			} else {
				const char* message = lua_tostring(L, -1);
				std::fprintf(stderr, "luabind: Lua error: %s\n", message ? message : "(error object is not a string)");
			}
#endif
		}

		// Called when the value returned from Lua cannot be converted to T.
		// Same reporting rules as call_error().
		template<typename T>
		void cast_error(lua_State* L)
		{
#ifndef LUABIND_NO_EXCEPTIONS
			throw cast_failed(L, typeid(T));
#else
			if(cast_failed_callback_fun e = get_cast_failed_callback()) {
				e(L, typeid(T));
			} else {
				std::fprintf(stderr, "luabind: cannot convert Lua %s to %s\n",
					lua_typename(L, lua_type(L, -1)), typeid(T).name());
			}
#endif
		}

#ifdef LUABIND_NO_EXCEPTIONS
		// Value returned from a call into Lua that failed (see call_error()
		// and cast_error()). There is nothing sensible to return for types
		// that cannot be value-initialized, such as references.
		template<typename Ret>
		Ret failed_call_result()
		{
			if constexpr(std::is_default_constructible<Ret>::value) {
				return Ret{};
			} else {
				assert(0 && "a call into Lua failed, exceptions are disabled and the return type"
					" cannot be default constructed");
				std::terminate();
			}
		}
#endif

		template< typename... Args >
		void expand_hack(Args... /*args*/)
		{}

	}
}

#endif
