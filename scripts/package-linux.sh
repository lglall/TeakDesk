#!/usr/bin/env bash
# Usage: scripts/package-linux.sh   (run on Linux with linuxdeploy + qt plugin + appimagetool in PATH)
# Prerequisite: cmake --preset release && cmake --build --preset release (or CI build dir via BUILD_DIR)
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build_dir="${BUILD_DIR:-$root/build/release}"
exe="$build_dir/TeakDesk"
if [ ! -f "$exe" ]; then
    echo "Release binary not found: $exe" >&2
    exit 1
fi

work="$root/build/appimage"
rm -rf "$work"
mkdir -p "$work"

cp "$root/assets/teakdesk.desktop" "$work/TeakDesk.desktop"
cp "$root/assets/icons/app_256.png" "$work/teakdesk.png"

if [ -n "${QT_ROOT_DIR:-}" ]; then
    export QMAKE="$QT_ROOT_DIR/bin/qmake"
fi
linuxdeploy \
    --appdir "$work/AppDir" \
    --executable "$exe" \
    --desktop-file "$work/TeakDesk.desktop" \
    --icon-file "$work/teakdesk.png" \
    --plugin qt

dist="$root/dist"
mkdir -p "$dist"
ARCH=x86_64 appimagetool "$work/AppDir" "$dist/TeakDesk-x86_64.AppImage"
ls -lh "$dist/TeakDesk-x86_64.AppImage"
