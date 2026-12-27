#!/bin/sh
# Unpacks the lin-x64 Rack SDK into ./Rack-SDK (git-ignored), which the Makefile picks up by default.
# Keep VERSION with RACK_SDK_VERSION in .github/workflows/build.yml.
set -eu

VERSION=2.6.6
SHA256=420da2452def7b195f98e3a0650c35f1e0f058a98a71840b4347d3d203618532
CACHE="${HOME}/.cache/rack-sdk"
ZIP="${CACHE}/Rack-SDK-${VERSION}-lin-x64.zip"

STAMP=Rack-SDK/.phoebe-sha256
[ "$(cat "$STAMP" 2>/dev/null)" = "$SHA256" ] && exit 0

mkdir -p "$CACHE"
if ! echo "${SHA256}  ${ZIP}" | sha256sum -c - >/dev/null 2>&1; then
    curl -fsSL --retry 3 -o "${ZIP}.$$" "https://vcvrack.com/downloads/Rack-SDK-${VERSION}-lin-x64.zip"
    echo "${SHA256}  ${ZIP}.$$" | sha256sum -c -
    mv "${ZIP}.$$" "$ZIP"
fi
rm -rf Rack-SDK
unzip -q "$ZIP" -d .
echo "$SHA256" >"$STAMP"
