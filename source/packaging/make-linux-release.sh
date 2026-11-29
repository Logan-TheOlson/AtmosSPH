#!/usr/bin/env bash
# Builds the self-contained Linux release: a single-file AppImage plus a plain tar.gz.
#   ./packaging/make-linux-release.sh [version]          (run from the repo's source/ directory or anywhere)
# Needs: cmake, ninja (or make), glslc, a C++20 compiler, SDL3's build dependencies, curl.
# ffmpeg is bundled from the BtbN static build for video recording (set SKIP_FFMPEG=1 to leave it out).
set -euo pipefail
VERSION="${1:-dev}"
SRC="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$SRC/build-release"
OUT="$SRC/dist"
mkdir -p "$OUT"

cmake -S "$SRC" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DNEBULARIS_STATIC=ON -DNEBULARIS_PORTABLE=ON
cmake --build "$BUILD" -j"$(nproc)"

STAGE="$(mktemp -d)"
APPDIR="$STAGE/Nebularis.AppDir"
mkdir -p "$APPDIR/usr/bin"
cp "$BUILD/bin/Nebularis" "$APPDIR/usr/bin/"
strip "$APPDIR/usr/bin/Nebularis" || true
cp "$SRC/packaging/nebularis.desktop" "$APPDIR/"
cp "$SRC/packaging/nebularis.png" "$APPDIR/"
ln -s usr/bin/Nebularis "$APPDIR/AppRun"

if [ -z "${SKIP_FFMPEG:-}" ]; then
    curl -L --fail -o "$STAGE/ffmpeg.tar.xz" https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-linux64-gpl.tar.xz
    tar -xf "$STAGE/ffmpeg.tar.xz" -C "$STAGE"
    cp "$STAGE"/ffmpeg-master-latest-linux64-gpl/bin/ffmpeg "$APPDIR/usr/bin/ffmpeg"
    cp "$STAGE"/ffmpeg-master-latest-linux64-gpl/LICENSE.txt "$APPDIR/FFMPEG-LICENSE-GPL.txt"
fi

# AppImage: one file, double-click to run (mark it executable first).
if [ ! -x "$STAGE/appimagetool" ]; then
    curl -L --fail -o "$STAGE/appimagetool" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
    chmod +x "$STAGE/appimagetool"
fi
ARCH=x86_64 "$STAGE/appimagetool" --appimage-extract-and-run "$APPDIR" "$OUT/Nebularis-$VERSION-x86_64.AppImage"

# Plain archive for people who prefer a folder (same files, no FUSE needed).
TAR="$STAGE/Nebularis-$VERSION-linux-x86_64"
mkdir -p "$TAR"
cp "$APPDIR/usr/bin/"* "$TAR/"
[ -f "$APPDIR/FFMPEG-LICENSE-GPL.txt" ] && cp "$APPDIR/FFMPEG-LICENSE-GPL.txt" "$TAR/"
tar -czf "$OUT/Nebularis-$VERSION-linux-x86_64.tar.gz" -C "$STAGE" "Nebularis-$VERSION-linux-x86_64"
rm -rf "$STAGE"
echo "Done: $OUT"
ls -lh "$OUT"
