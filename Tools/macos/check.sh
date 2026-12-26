#!/bin/bash
# Exercises the macOS keystroke rewrite and the French accents against an offscreen AppKit field.
set -euo pipefail
cd "$(dirname "$0")/../.."

build_dir=$(mktemp -d "${TMPDIR:-/tmp}/vikey-macos.XXXXXX")
trap 'rm -rf "$build_dir"' EXIT
build() {
    xcrun clang++ -std=c++17 -fobjc-arc -Wno-deprecated-declarations -IEngine -IEngine/platforms \
        -framework Cocoa -framework Carbon -framework ApplicationServices \
        "Tools/macos/$1.mm" App/Core/VikeyCore.mm \
        Engine/Engine.cpp Engine/Vietnamese.cpp Engine/SmartSwitchKey.cpp \
        -o "$build_dir/$1"
}
build spotlight_replacement & first=$!
build french_accents
wait "$first"
"$build_dir/spotlight_replacement"
"$build_dir/french_accents"
