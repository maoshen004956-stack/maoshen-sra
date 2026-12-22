#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/../.."
root="$PWD"
bank="${MAOJAM_STUDIO_DIR:-${MAOJAM_OUT:-$root/cmake-build-apple}/Private}"
work=$(mktemp -d "${TMPDIR:-/tmp}/maojam-studio.XXXXXXXX")
cd "$work"
lib=("$bank/Sfizz/mac/libsfizz.a" -framework CoreFoundation)
flags=(-std=c++17 -O2 -DMAOJAM_SFIZZ=1 -DMAOJAM_OFFLINE_RENDER=1 "-I$root/Core" "-I$bank/Sfizz/include")
c++ "${flags[@]}" "$root/Tests/Core/StudioTests.cpp" "${lib[@]}" -o studio-test
./studio-test "$bank/Pro"
cc -O2 -std=gnu99 -c "$root"/Vendor/libsracore/*.c
c++ "${flags[@]}" -c "$root/Core/Engine.cpp"
c++ "${flags[@]}" "$root/Tests/Core/StudioPreview.cpp" ./*.o "${lib[@]}" -o preview
./preview "$root/Resources/Sounds/GeneralUser-GS.sf3" "$root/Resources/Styles/10 Copper Blues.mid" "$bank/Pro"
test "$(wc -c < studio.raw)" -eq 11443200
if cmp -s studio.raw standard.raw; then echo 'Studio and standard recordings are identical' >&2;exit 1;fi
echo "48 kHz f32le stereo files in $work"
c++ "${flags[@]}" "$root/Tests/Core/EngineTests.cpp" ./*.o "${lib[@]}" -o engine-test
c++ "${flags[@]}" "$root/Tests/Core/MidiSongTests.cpp" ./*.o "${lib[@]}" -o song-test
c++ "${flags[@]}" "$root/Tests/Core/SongStudioTests.cpp" ./*.o "${lib[@]}" -o song-studio-test
cd "$root"
for sf in Resources/Sounds/GeneralUser-GS.sf3 "Resources/Sounds/FluidR3 GM.sf2";do
    "$work/song-studio-test" "$sf" "$bank/Pro" Resources/Jazz-Cafe.mid
done
"$work/engine-test" Resources/Sounds/GeneralUser-GS.sf3 Resources/Styles/*.mid
"$work/song-test" Tests/Fixtures/MaoJam-Demo.mid Resources/Sounds/GeneralUser-GS.sf3 "Resources/Sounds/FluidR3 GM.sf2"
