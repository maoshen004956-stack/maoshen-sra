#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Build the complete source archive from an explicit allowlist.
set -euo pipefail
cd "$(dirname "$0")/.."
out="${MAOJAM_OUT:-$PWD/cmake-build-apple}"
version="$(sed -n 's/^project(MaoJam VERSION \([^ ]*\).*/\1/p' CMakeLists.txt)"
dep="cmake-build-apple/deps/JUCE-9.0.7.tar.gz"
pkg="$out/deps/JUCE-9.0.7.tar.gz"
if [[ ! -f "$pkg" ]]; then
  echo "Build with Scripts/build.sh mac and the default JUCE dependency first." >&2
  exit 1
fi
echo "3c05d36036cd218d4102183e202175a73560b97b083ae3b31a39e02ea012d4d9  $pkg" | shasum -a 256 -c -
mkdir -p "$out/Products"
name="MaoJam-$version-source"
archive="$out/Products/$name.tar.gz"
work="$(mktemp -d "${TMPDIR:-/tmp}/maojam-source.XXXXXXXX")"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/$name/$(dirname "$dep")"
cp "$pkg" "$work/$name/$dep"
cp -R Art CMakeLists.txt Core Docs LICENSE README.md Resources Scripts Source Tests Tools Vendor "$work/$name/"
mkdir "$work/$name/Online"
cp Online/{README.md,compat.py,pack.py,verify.py,treecheck.py,smoke.py,service.py,probe.cpp,convert.cpp,maojam.service} "$work/$name/Online/"
COPYFILE_DISABLE=1 tar -czf "$archive" --exclude='.DS_Store' --exclude='__pycache__' --exclude='*.pyc' -C "$work" "$name"
tar -tzf "$archive" > "$work/files.txt"
grep -Fx "$name/$dep" "$work/files.txt" >/dev/null
echo "$archive"
