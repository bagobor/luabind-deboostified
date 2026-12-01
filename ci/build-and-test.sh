#!/usr/bin/env bash
# Builds luabind and runs its tests in both error-reporting modes:
# with C++ exceptions (the full suite) and with LUABIND_NO_EXCEPTIONS
# (the default, which runs test_no_exceptions).
#
#   LUA_INCLUDE_DIR=... LUA_LIBRARY=... ci/build-and-test.sh <build-dir> [extra cmake args]
#
# BUILD_TYPE picks the configuration (default Release).

set -euo pipefail

build=${1:?usage: build-and-test.sh <build-dir> [extra cmake args]}
shift
root=$(cd "$(dirname "$0")/.." && pwd)
config=${BUILD_TYPE:-Release}
: "${LUA_INCLUDE_DIR:?set LUA_INCLUDE_DIR}"
: "${LUA_LIBRARY:?set LUA_LIBRARY}"

for no_exceptions in OFF ON; do
	dir=$build/no-exceptions-$no_exceptions
	echo "::group::LUABIND_NO_EXCEPTIONS=$no_exceptions"
	cmake -S "$root" -B "$dir" \
		-DCMAKE_BUILD_TYPE="$config" \
		-DLUABIND_NO_EXCEPTIONS="$no_exceptions" \
		-DLUA_INCLUDE_DIR="$LUA_INCLUDE_DIR" \
		-DLUA_LIBRARY="$LUA_LIBRARY" \
		"$@"
	cmake --build "$dir" --config "$config" --parallel
	(cd "$dir" && ctest -C "$config" --output-on-failure)
	echo "::endgroup::"
done
