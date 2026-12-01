#!/usr/bin/env bash
# Downloads and builds a Lua implementation for testing luabind.
#
#   ci/install-lua.sh <5.x.y | luajit> <work-dir>
#
# PUC Lua releases are checked against their published SHA-256 and built with
# ci/puc-lua/CMakeLists.txt. "luajit" builds the head of LuaJIT's v2.1 branch
# (LuaJIT publishes no numbered releases). On Windows, run it from a shell
# with the MSVC environment set up.
#
# Prints LUA_INCLUDE_DIR=... and LUA_LIBRARY=... lines, and appends them to
# $GITHUB_ENV when that is set.

set -euo pipefail

version=${1:?usage: install-lua.sh <5.x.y | luajit> <work-dir>}
work=${2:?usage: install-lua.sh <5.x.y | luajit> <work-dir>}
here=$(cd "$(dirname "$0")" && pwd)

mkdir -p "$work"
work=$(cd "$work" && pwd)
prefix=$work/install

case "$(uname -s)" in
	MINGW*|MSYS*|CYGWIN*) windows=1 ;;
	*) windows=0 ;;
esac

sha256() {
	if command -v sha256sum >/dev/null; then sha256sum "$1" | cut -d' ' -f1
	else shasum -a 256 "$1" | cut -d' ' -f1
	fi
}

if [ "$version" = luajit ]; then
	src=$work/luajit
	rm -rf "$src"
	git clone --quiet --depth 1 --branch v2.1 https://github.com/LuaJIT/LuaJIT.git "$src"
	echo "LuaJIT v2.1 at $(git -C "$src" log -1 --format='%h (%cs)')" >&2
	if [ "$windows" = 1 ]; then
		# Git Bash's /usr/bin/link would shadow the MSVC linker.
		msvc_bin=$(dirname "$(command -v cl)")
		(cd "$src/src" && PATH="$msvc_bin:$PATH" cmd //c "msvcbuild.bat static")
		include_dir=$src/src
		library=$src/src/lua51.lib
	else
		jobs=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)
		export MACOSX_DEPLOYMENT_TARGET=${MACOSX_DEPLOYMENT_TARGET:-11.0}
		make -C "$src" -j"$jobs" BUILDMODE=static >/dev/null
		make -C "$src" install PREFIX="$prefix" >/dev/null
		include_dir=$prefix/include/luajit-2.1
		library=$prefix/lib/libluajit-5.1.a
	fi
else
	case "$version" in
		5.1.5) expected=2640fc56a795f29d28ef15e13c34a47e223960b0240e8cb0a82d9b0738695333 ;;
		5.2.4) expected=b9e2e4aad6789b3b63a056d442f7b39f0ecfca3ae0f1fc0ae4e9614401b69f4b ;;
		5.3.6) expected=fc5fd69bb8736323f026672b1b7235da613d7177e72558893a0bdcd320466d60 ;;
		5.4.9) expected=2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6 ;;
		5.5.1) expected=1c4b4068d67061f2a2231ad2b5422e77acea1487ea9890f6320af614f4373dce ;;
		*) echo "no checksum recorded for Lua $version; add it to $0" >&2; exit 1 ;;
	esac
	tarball=$work/lua-$version.tar.gz
	curl -sSfL --retry 3 -o "$tarball" "https://www.lua.org/ftp/lua-$version.tar.gz"
	actual=$(sha256 "$tarball")
	if [ "$actual" != "$expected" ]; then
		echo "checksum mismatch for lua-$version.tar.gz: $actual" >&2
		exit 1
	fi
	tar -xzf "$tarball" -C "$work"
	cmake -S "$here/puc-lua" -B "$work/build" -DLUA_SOURCE_DIR="$work/lua-$version" \
		-DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_BUILD_TYPE=Release >/dev/null
	cmake --build "$work/build" --config Release --target install >/dev/null
	include_dir=$prefix/include
	if [ "$windows" = 1 ]; then library=$prefix/lib/lua.lib; else library=$prefix/lib/liblua.a; fi
fi

test -f "$include_dir/lua.h"
test -f "$library"
echo "LUA_INCLUDE_DIR=$include_dir"
echo "LUA_LIBRARY=$library"
if [ -n "${GITHUB_ENV:-}" ]; then
	echo "LUA_INCLUDE_DIR=$include_dir" >> "$GITHUB_ENV"
	echo "LUA_LIBRARY=$library" >> "$GITHUB_ENV"
fi
