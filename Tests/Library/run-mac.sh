#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Usage: Tests/Library/run-mac.sh /absolute/path/to/JUCE
set -euo pipefail
juce_dir="${1:-${JUCE_DIR:-}}"
if [[ ! -f "$juce_dir/modules/juce_core/juce_core.mm" ]]; then
    echo "Pass the path to the JUCE 9.0.7 source folder." >&2
    exit 2
fi
modules="$(cd "$juce_dir/modules" && pwd)"
root="$(cd "$(dirname "$0")/../.." && pwd)"
build="$(mktemp -d "${TMPDIR:-/tmp}/maojam-library-test.XXXXXXXX")"
trap 'rm -rf "$build"' EXIT
cd "$build"
clang -std=gnu99 -O1 -c "$root"/Vendor/libsracore/*.c
clang++ -std=c++17 -O1 -DNDEBUG -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 \
    -DJUCE_STANDALONE_APPLICATION=1 -DJUCE_USE_CURL=0 \
    -I "$modules" -I "$root/Core" -I "$root/Vendor" -I "$root/Source" \
    "$root/Source/Library.cpp" "$root/Tests/Library/LibraryTests.cpp" \
    "$root/Core/Engine.cpp" "$modules/juce_core/juce_core.mm" \
    "$modules/juce_core/juce_core_CompilationTime.cpp" ./*.o \
    -framework Cocoa -framework IOKit -framework Security -framework Foundation -lz \
    -o ./library-test
./library-test "${2:-$root/Resources}"
