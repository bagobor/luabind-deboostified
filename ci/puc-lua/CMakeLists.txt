# Builds PUC Lua from an unpacked lua.org release as a static library and
# installs it with its headers, so luabind can be tested against any Lua
# version with the same commands on Linux, macOS and Windows.
#
#   cmake -S ci/puc-lua -B build-lua -DLUA_SOURCE_DIR=<lua-5.x.y> -DCMAKE_INSTALL_PREFIX=<prefix>
#   cmake --build build-lua --config Release --target install
#
# Then configure luabind with LUA_INCLUDE_DIR=<prefix>/include and
# LUA_LIBRARY=<prefix>/lib/<lua library>.

cmake_minimum_required(VERSION 3.10)
project(lua C)

set(LUA_SOURCE_DIR "" CACHE PATH "Unpacked Lua release (the folder holding src/)")
if(NOT EXISTS "${LUA_SOURCE_DIR}/src/lua.h")
	message(FATAL_ERROR "LUA_SOURCE_DIR must point at an unpacked Lua release")
endif()

file(GLOB LUA_SOURCES "${LUA_SOURCE_DIR}/src/*.c")
# Leave out the stand-alone interpreter and compiler.
list(FILTER LUA_SOURCES EXCLUDE REGEX "/(lua|luac|onelua)\\.c$")

add_library(lua STATIC ${LUA_SOURCES})
target_include_directories(lua PUBLIC "${LUA_SOURCE_DIR}/src")
if(UNIX)
	target_compile_definitions(lua PRIVATE LUA_USE_POSIX)
endif()

install(TARGETS lua ARCHIVE DESTINATION lib)
foreach(header lua.h luaconf.h lualib.h lauxlib.h lua.hpp)
	if(EXISTS "${LUA_SOURCE_DIR}/src/${header}")
		install(FILES "${LUA_SOURCE_DIR}/src/${header}" DESTINATION include)
	endif()
endforeach()
