#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
src="$PWD"
./Scripts/prepare-fluid.sh
out="${MAOJAM_OUT:-$src/cmake-build-apple}"
juce="${JUCE_DIR:-$out/deps/JUCE-9.0.7}"
pkg="$out/deps/JUCE-9.0.7.tar.gz"
mkdir -p "$out/deps" "$out/Products"
if [[ ! -f "$juce/CMakeLists.txt" ]]; then
  if [[ -n "${JUCE_DIR:-}" ]]; then echo "JUCE_DIR must point to the JUCE 9.0.7 source directory" >&2; exit 1; fi
  if [[ ! -f "$pkg" ]]; then
    curl --fail --location --retry 2 https://codeload.github.com/juce-framework/JUCE/tar.gz/refs/tags/9.0.7 -o "$pkg.partial"
    mv "$pkg.partial" "$pkg"
  fi
  echo "3c05d36036cd218d4102183e202175a73560b97b083ae3b31a39e02ea012d4d9  $pkg" | shasum -a 256 -c -
  tar -xzf "$pkg" -C "$out/deps"
fi
export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-5}"
version="$(sed -n 's/^project(MaoJam VERSION \([^ ]*\).*/\1/p' CMakeLists.txt)"
gen=(-S "$src" "-DJUCE_DIR=$juce" "-DMAOJAM_BUILD=${BUILD_NUMBER:-11}" "-DMAOJAM_ID=${BUNDLE_ID:-cn.lbiya.maojam}")
sra=""
if [[ -f "$out/Private/SRA/catalog.json" && "${MAOJAM_BASE_ONLY:-0}" != 1 ]]; then
    sra="$out/Private/SRA"
    version="$version-Full"
fi
studio="$out/Private"
if [[ "${1:-mac}" == sim ]]; then studio=""; fi
gen+=("-DMAOJAM_SRA_DIR=$sra" "-DMAOJAM_STUDIO_DIR=$studio")
case "${1:-mac}" in
 mac|qa)
    qa=OFF
    [[ "${1:-mac}" != qa ]] || qa=ON
    b="$out/mac"
    cmake "${gen[@]}" -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 "-DCMAKE_OSX_ARCHITECTURES=${MAC_ARCHS:-arm64;x86_64}" -DMAOJAM_QA="$qa"
    cmake --build "$b" --target MaoJam
    app="$b/MaoJam_artefacts/Release/MaoJam.app"
    if [[ "$qa" == ON ]]; then
      "$app/Contents/MacOS/MaoJam"
      exit
    fi
    codesign --force --options runtime --sign "${MAC_SIGN_ID:--}" "$app"
    codesign --verify --strict --deep "$app"
    stage="$(mktemp -d "$out/stage-XXXXXX")"
    trap 'rm -rf "$stage"' EXIT
    ditto "$app" "$stage/MaoJam.app"
    ln -s /Applications "$stage/Applications"
    dmg="$out/Products/MaoJam-$version-macOS.dmg"
    hdiutil create -quiet -ov -format UDZO -volname "MaoJam" -srcfolder "$stage" "$dmg"
    hdiutil verify "$dmg" >/dev/null
    echo "$dmg"
    ;;
 ios|sim|xcode)
    b="$out/$1"
    XCODE_XCCONFIG_FILE="$src/Scripts/Configure.xcconfig" cmake "${gen[@]}" -B "$b" -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0
    if [[ "$1" == xcode ]]; then echo "$b/MaoJam.xcodeproj"; exit; fi
    sdk=iphoneos; destination="generic/platform=iOS"
    if [[ "$1" == sim ]]; then sdk=iphonesimulator; destination="generic/platform=iOS Simulator"; fi
    xcodebuild -project "$b/MaoJam.xcodeproj" -scheme MaoJam -configuration Release -sdk "$sdk" -derivedDataPath "$b/Derived" -destination "$destination" ARCHS=arm64 CODE_SIGNING_ALLOWED=NO build
    app="$b/MaoJam_artefacts/Release/MaoJam.app"
    plutil -lint "$app/Info.plist" "$app/PrivacyInfo.xcprivacy"
    zip="$out/Products/MaoJam-$version-$sdk-arm64.zip"
    ditto --norsrc -c -k --keepParent "$app" "$zip"
    echo "$zip"
    ;;
 *) echo "Usage: Scripts/build.sh mac | sim | ios | xcode | qa"; exit 1 ;;
esac
