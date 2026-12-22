#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Run with numpy + soundfile installed in the active Python 3 environment.
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
out="${MAOJAM_OUT:-$root/cmake-build-apple}"
cache="$out/deps/studio"
mkdir -p "$cache" "$out/Private"
cache="$(cd "$cache" && pwd)"
target="$(cd "$out/Private" && pwd)"
for tool in ninja 7zz cmake python3; do command -v "$tool" >/dev/null; done
python3 -c 'import numpy,soundfile'
cd "$cache"
fetch() {
    if [[ ! -f "$1" ]]; then
        curl -fL --retry 3 "$3" -o "$1.partial"
        echo "$2  $1.partial" | shasum -a 256 -c -
        mv "$1.partial" "$1"
    fi
    echo "$2  $1" | shasum -a 256 -c -
}
rev=8f58bd979305f454989c9c783c6ec0a21fe8dc41
fetch sfizz-pin.tgz 46270a748131605e72dd3c44f9b0aa547e57f318a197b803030383a67599e2dd "https://codeload.github.com/sfztools/sfizz/tar.gz/$rev"
fetch guitar.7z 07c8cdf94dc9b4875ff6c43e51440d84f939a45530060c0761093a56d4a1f032 https://github.com/freepats/electric-guitar-FSBS-clean/releases/download/2026-08-07/EGuitarFSBS-clean-bridge-small-SFZ+FLAC-20260807.7z
fetch bass.7z 36f87ec9eb086ef25050312522aacf71213c582f46989e0c5a12681304596587 https://github.com/freepats/electric-bass-YR/releases/download/2019-09-30/FingerBassYR-SFZ+FLAC-20190930.7z
fetch drums.7z 89261006296a9a4d93dfda2c1c5a3925215e24329f408c2c8bc1bcf6ea123c8f https://github.com/freepats/muldjordkit/releases/download/2020-10-18/MuldjordKit-SFZ+FLAC-20201018.7z
fetch piano.tar.xz 58750eb1366761e187f71ddb9b932355ea894d28ec4331e74ab8acb44c819936 https://freepats.zenvoid.org/Piano/SalamanderGrandPiano/SalamanderGrandPianoV3+20161209_44khz16bit.tar.xz
fetch dist1.7z 86715a19fc8da8e9145203be9457d99476c0fe896a64f2adf21e184519302b14 https://github.com/freepats/electric-guitar-FSBS-dist1/releases/download/2022-09-11/EGuitarFSBS-dist1-SFZ+FLAC-20220911.7z
fetch dist2.7z fee513712e10b31c78e45c7263c2860882c8e462d1733a7876a0d97d14303f4c https://github.com/freepats/electric-guitar-FSBS-dist2/releases/download/2022-09-11/EGuitarFSBS-dist2-SFZ+FLAC-20220911.7z
fetch jazz.7z c584f2e176575ba78c2ae8f45e04309badd0c912e654582880dba3146715c688 https://github.com/freepats/electric-guitar-FSBS-jazz/releases/download/2026-08-07/EGuitarFSBS-jazz-SFZ+FLAC-20260807.7z
fetch nylon.7z 903916921a21662d2237ade7f0e98e55de93cb7b86da219e4e10f4ad385b8f5e https://freepats.zenvoid.org/Guitar/SpanishClassicalGuitar/SpanishClassicalGuitar-SFZ+FLAC-20190618.7z
mkdir -p packs
for f in drums.7z guitar.7z bass.7z dist1.7z dist2.7z jazz.7z nylon.7z; do 7zz x -aoa -opacks "$f"; done
tar xf piano.tar.xz -C packs
tar xf sfizz-pin.tgz
src="$cache/sfizz-$rev"
# CMake 3.22 in script mode needs literal "APPLE" when merging archives.
sed -i '' '1i\
cmake_policy(SET CMP0054 NEW)
' "$src/cmake/MergeStaticLibs.cmake"
export CPM_SOURCE_CACHE="$cache/cpm"
build_archive() {
    local name="$1"
    shift
    cmake -S "$src" -B "$name" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DSFIZZ_RENDER=OFF -DSFIZZ_UNRANDOMIZE=OFF -DSFIZZ_SHARED=OFF \
        -DSFIZZ_BUNDLED_STATIC=ON -DENABLE_LTO=OFF "$@"
    cmake --build "$name" --target sfizz_static -j "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
}
for arch in arm64 x86_64;do
    build_archive "$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 "-DCMAKE_OSX_ARCHITECTURES=$arch"
done
build_archive ios -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY
mkdir -p "$target"/Sfizz/{mac,ios,include}
cp "$src"/src/sfizz{,_message}.h "$target/Sfizz/include/"
lipo -create arm64/src/libsfizz.a x86_64/src/libsfizz.a -output "$target/Sfizz/mac/libsfizz.a"
cp ios/src/libsfizz.a "$target/Sfizz/ios/"
python3 "$root/Scripts/studio-pack.py" packs "$target/Pro"
python3 "$root/Scripts/studio-guitars.py" packs "$target/Pro"
python3 "$root/Scripts/studio-notices.py" "$src" "$CPM_SOURCE_CACHE" "$target/Pro"
