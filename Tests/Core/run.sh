#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
set -eu
cd "$(dirname "$0")/../.."
root="$PWD"
out=$(mktemp -d "${TMPDIR:-/tmp}/maojam-engine.XXXXXXXX")
trap 'rm -rf "$out"' EXIT
flags="-O2 -Wall -Wextra"
if test "${SANITIZE:-0}" = 1; then
    flags="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer"
elif test "${SANITIZE:-0}" = thread; then
    flags="-O1 -g -fsanitize=thread -fno-omit-frame-pointer"
fi
(cd "$out" && "${CC:-cc}" -std=gnu99 $flags -c "$root"/Vendor/libsracore/*.c)
"${CC:-cc}" -std=gnu99 $flags Tests/Core/StyleOrder.c "$out"/*.o -lm -o "$out/order"
"$out/order"
"${CXX:-c++}" -std=c++17 -pthread $flags -ICore Core/Engine.cpp Tests/Core/EngineTests.cpp "$out"/*.o -o "$out/tests"
"$out/tests" "${FONT:-Resources/Sounds/GeneralUser-GS.sf3}" Resources/Styles/*.mid
"${CXX:-c++}" -std=c++17 -pthread $flags -ICore Core/Engine.cpp Tests/Core/MidiSongTests.cpp "$out"/*.o -o "$out/songs"
set -- Tests/Fixtures/MaoJam-Demo.mid Resources/Sounds/GeneralUser-GS.sf3
if test -f "Resources/Sounds/FluidR3 GM.sf2"; then set -- "$@" "Resources/Sounds/FluidR3 GM.sf2"; fi
"$out/songs" "$@"
