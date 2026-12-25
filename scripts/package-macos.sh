#!/usr/bin/env bash
# Usage: scripts/package-macos.sh   (run on macOS)
# Prerequisite: cmake --preset release && cmake --build --preset release (or CI build dir via BUILD_DIR)
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build_dir="${BUILD_DIR:-$root/build/release}"
app="$build_dir/TeakDesk.app"
if [ ! -d "$app" ]; then
    echo "Release bundle not found: $app" >&2
    exit 1
fi

plugins="$build_dir/plugin-templates"
if [ ! -d "$plugins" ]; then
    echo "Release plugin templates not found: $plugins" >&2
    exit 1
fi
mkdir -p "$app/Contents/PlugIns"
rm -rf "$app/Contents/PlugIns/plugin-templates"
cp -R "$plugins" "$app/Contents/PlugIns/plugin-templates"

QT_BIN="${QT_ROOT_DIR:+$QT_ROOT_DIR/bin/}"
dist="$root/dist"
mkdir -p "$dist"
"${QT_BIN}macdeployqt" "$app" -dmg -always-overwrite
mv "$build_dir"/TeakDesk*.dmg "$dist"/ 2>/dev/null || true
ls -lh "$dist"/TeakDesk*.dmg
