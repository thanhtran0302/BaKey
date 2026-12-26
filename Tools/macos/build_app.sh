#!/bin/bash
# Builds build/BaKey.app for this Mac with Apple's Command Line Tools only (no Xcode, no xcodegen).
# The version and bundle id come from project.yml. Signed ad hoc: for this Mac, not for distribution.
set -euo pipefail
cd "$(dirname "$0")/../.."

yml() { sed -n "s/^ *$1: *\"\{0,1\}\([^\"]*\)\"\{0,1\} *$/\1/p" project.yml | head -1; }
version=$(yml MARKETING_VERSION); build=$(yml CURRENT_PROJECT_VERSION)
bundle_id=$(yml PRODUCT_BUNDLE_IDENTIFIER); min=$(yml macOS)
arch=$(uname -m)
out=build/BaKey.app
obj=$(mktemp -d "${TMPDIR:-/tmp}/bakey-build.XXXXXX")
trap 'rm -rf "$obj"' EXIT

echo "BaKey $version ($build), $arch, macOS $min+"
flags=(-std=c++17 -O2 -w -arch "$arch" -mmacosx-version-min="$min" -IEngine -IEngine/platforms)
pids=()
for f in Engine/*.cpp; do
    xcrun clang++ "${flags[@]}" -c "$f" -o "$obj/$(basename "$f" .cpp).o" & pids+=($!)
done
xcrun clang++ "${flags[@]}" -fobjc-arc -c App/Core/VikeyCore.mm -o "$obj/VikeyCore.o" & pids+=($!)
for p in "${pids[@]}"; do wait "$p"; done

# objects go straight to the linker: with whole-module optimization, Swift 5.8 reads .o arguments as source files
objects=(); for o in "$obj"/*.o; do objects+=(-Xlinker "$o"); done
sources=()
while IFS= read -r -d '' f; do sources+=("$f"); done < <(find App -name '*.swift' -print0)
xcrun swiftc -O -whole-module-optimization -target "$arch-apple-macosx$min" -parse-as-library -module-name Vikey \
    -import-objc-header App/Core/Vikey-Bridging-Header.h -Xcc -IEngine -Xcc -IEngine/platforms \
    "${sources[@]}" "${objects[@]}" -framework Cocoa -framework Carbon -framework ApplicationServices -lc++ \
    -o "$obj/BaKey"

rm -rf "$out"
mkdir -p "$out/Contents/MacOS" "$out/Contents/Resources"
cp "$obj/BaKey" "$out/Contents/MacOS/BaKey"
cp App/Resources/Emoji.json App/Resources/Sounds/*.caf "$out/Contents/Resources/"
plist="$out/Contents/Info.plist"
sed -e 's/$(EXECUTABLE_NAME)/BaKey/' -e 's/$(PRODUCT_NAME)/BaKey/' -e "s/\$(PRODUCT_BUNDLE_IDENTIFIER)/$bundle_id/" \
    -e "s/\$(MARKETING_VERSION)/$version/" -e "s/\$(CURRENT_PROJECT_VERSION)/$build/" \
    -e "s/\$(MACOSX_DEPLOYMENT_TARGET)/$min/" App/Info.plist > "$plist"
/usr/libexec/PlistBuddy -c 'Add :CFBundleIconFile string AppIcon' "$plist"
if grep -q '\$(' "$plist"; then echo "Info.plist still has an unfilled variable" >&2; exit 1; fi

mkdir "$obj/AppIcon.iconset"
for s in 16 32 128 256 512; do
    sips -z $s $s design/BaKey-1024.png --out "$obj/AppIcon.iconset/icon_${s}x$s.png" >/dev/null
    sips -z $((s * 2)) $((s * 2)) design/BaKey-1024.png --out "$obj/AppIcon.iconset/icon_${s}x$s@2x.png" >/dev/null
done
iconutil -c icns "$obj/AppIcon.iconset" -o "$out/Contents/Resources/AppIcon.icns"

codesign --force --options runtime --entitlements App/Vikey.entitlements --sign - "$out"
codesign --verify --strict "$out"
echo "Built $out"
