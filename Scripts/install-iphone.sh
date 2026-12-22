#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Example: Scripts/install-iphone.sh <wired-device-UDID> <development-team-id>
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $# == 2 && "$1" =~ ^[A-Za-z0-9-]+$ && "$2" =~ ^[A-Za-z0-9]+$ ]] || {
  echo 'Provide the iPhone device identifier and Apple development Team ID.' >&2
  exit 2
}
device="$1"
team="$2"
out="${MAOJAM_OUT:-$PWD/cmake-build-apple}"
if [[ ! -f "$out/Private/SRA/catalog.json" ]]; then
  echo "Prepare the full local library with Scripts/add-styles.py first." >&2
  exit 1
fi
unset MAOJAM_BASE_ONLY
./Scripts/build.sh xcode
b="$out/xcode"
xcodebuild -project "$b/MaoJam.xcodeproj" -scheme MaoJam -configuration Release \
    -sdk iphoneos -destination "platform=iOS,id=$device" -derivedDataPath "$b/Derived" \
    -allowProvisioningUpdates -allowProvisioningDeviceRegistration \
    DEVELOPMENT_TEAM="$team" CODE_SIGN_STYLE=Automatic CODE_SIGN_IDENTITY="Apple Development" \
    CODE_SIGNING_ALLOWED=YES build
app="$b/MaoJam_artefacts/Release/MaoJam.app"
codesign --verify --deep --strict "$app"
cmp "$out/Private/SRA/catalog.json" "$app/SRA/catalog.json"
xcrun devicectl device install app --device "$device" "$app"
echo "MaoJam installed. Open it on the iPhone to test."
