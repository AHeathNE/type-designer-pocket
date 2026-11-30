#!/usr/bin/env bash
# Downloads the pinned PVSnesLib release (the SNES toolchain, MIT) into vendor/pvsneslib (not committed).
# Usage: tools/get-pvsneslib.sh
set -euo pipefail

VERSION="4.8.0"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$ROOT/vendor/pvsneslib"

case "$(uname -s)-$(uname -m)" in
  Linux-x86_64) ASSET="pvsneslib_480_64b_linux_release.zip";  SHA="2ff760177c05fb1cf9f7eb33f5d430ffbac5bccaa90996d70f322f08405cee49" ;;
  Darwin-*)     ASSET="pvsneslib_480_64b_darwin_release.zip"; SHA="9677aa5b31a9ac5c166ca91faab1acad553bca0f4a779b322082f8eb7564b87c" ;;
  *) echo "No pinned PVSnesLib build for $(uname -s)-$(uname -m). Get one from https://github.com/alekmaul/pvsneslib/releases" >&2; exit 1 ;;
esac

if [ -x "$DEST/devkitsnes/bin/816-tcc" ] && [ "$(cat "$DEST/.version" 2>/dev/null)" = "$VERSION" ]; then
  echo "PVSnesLib $VERSION already in vendor/pvsneslib"; exit 0
fi

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
URL="https://github.com/alekmaul/pvsneslib/releases/download/$VERSION/$ASSET"
echo "Downloading $URL"
curl -fL --retry 3 -o "$TMP/$ASSET" "$URL"
echo "$SHA  $TMP/$ASSET" | sha256sum -c -

rm -rf "$DEST"
mkdir -p "$TMP/x" "$ROOT/vendor"
unzip -q "$TMP/$ASSET" -d "$TMP/x"
# the zip holds one folder (pvsneslib/); take whatever its top level is
TOP="$(find "$TMP/x" -mindepth 1 -maxdepth 1 -type d | head -1)"
mv "$TOP" "$DEST"
chmod +x "$DEST"/devkitsnes/bin/* "$DEST"/devkitsnes/tools/* 2>/dev/null || true
echo "$VERSION" > "$DEST/.version"
echo "PVSnesLib $VERSION installed in vendor/pvsneslib"
