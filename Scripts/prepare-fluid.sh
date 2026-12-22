#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Retrieve only the original SoundFont. Do not install Debian software.
set -euo pipefail
cd "$(dirname "$0")/.."
dest="Resources/Sounds/FluidR3 GM.sf2"
hash="74594e8f4250680adf590507a306655a299935343583256f3b722c48a1bc1cb0"
if [[ -f "$dest" ]]; then
    echo "$hash  $dest" | shasum -a 256 -c -
    exit
fi
temp="$(mktemp -d "${TMPDIR:-/tmp}/maojam-sf2.XXXXXXXX")"
trap 'rm -rf "$temp"' EXIT
curl --fail --location --retry 2 https://deb.debian.org/debian/pool/main/f/fluid-soundfont/fluid-soundfont-gm_3.1-5.3_all.deb -o "$temp/font.deb"
echo "6f531493ac4e4d9772fd96b2488ea1790af81c196135fbdd25997da0781fc60e  $temp/font.deb" | shasum -a 256 -c -
ar -p "$temp/font.deb" data.tar.xz | tar -xJOf - ./usr/share/sounds/sf2/FluidR3_GM.sf2 > "$temp/font.sf2"
echo "$hash  $temp/font.sf2" | shasum -a 256 -c -
mkdir -p Resources/Sounds
mv "$temp/font.sf2" "$dest"
