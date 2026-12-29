#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=build/mac
app="$root/VoltPerch.app"
res="$app/Contents/Resources"
dist=dist/mac
mkdir -p "$root/VoltPerch.iconset" "$app/Contents/MacOS" "$res" "$dist"
cp macos/Info.plist "$app/Contents/"
cp -R macos/zh-Hans.lproj "$res/"
cp LICENSE NOTICE THIRD_PARTY_NOTICES.md "$res/"
plutil -lint "$app/Contents/Info.plist" "$res/zh-Hans.lproj/InfoPlist.strings"
xcrun swift --version
xcrun swift macos/Icon.swift
iconutil -c icns "$root/VoltPerch.iconset" -o "$res/VoltPerch.icns"

sources=(macos/{Battery,Bluetooth,Monitor,Panel,main}.swift)
common=(-swift-version 5 -import-objc-header macos/Bridge.h -I include -Xcc -Iinclude
        -framework SwiftUI -framework AppKit -framework CoreBluetooth -framework IOKit
        -framework GameController -framework ServiceManagement -framework UserNotifications)
for arch in x86_64 arm64; do
    target="$arch-apple-macosx13.0"
    mkdir -p "$root/$arch"
    objects=()
    for src in engine/{frame,hidpp_packets,razer_packets,apple_packets}.c core/hid_percent.c macos/HID.m; do
        obj="$root/$arch/$(basename "$src").o"
        opts=(-std=c11 -Wall -Wextra -Werror -Os -Iinclude -target "$target")
        if [[ "$src" == *.m ]]; then opts+=(-fobjc-arc); fi
        xcrun clang "${opts[@]}" -c "$src" -o "$obj"
        objects+=("$obj")
    done
    if [[ "$(uname -m)" == "$arch" ]]; then
        xcrun swiftc "${common[@]}" -target "$target" -D TESTING -typecheck \
            "${sources[@]}" macos/Tests.swift
    fi
    xcrun swiftc "${common[@]}" -target "$target" -Osize -whole-module-optimization \
        "${sources[@]}" "${objects[@]}" -o "$root/$arch/VoltPerch"
    if [[ "$(uname -m)" == "$arch" ]]; then
        xcrun swiftc "${common[@]}" -target "$target" -D TESTING \
            "${sources[@]}" macos/Tests.swift "${objects[@]}" -o "$root/tests"
        "$root/tests"
    fi
done

bin="$app/Contents/MacOS/VoltPerch"
lipo -create "$root/arm64/VoltPerch" "$root/x86_64/VoltPerch" -output "$bin"
lipo "$bin" -verify_arch arm64 x86_64
lipo -info "$bin"
otool -L "$bin" | tee "$root/imports.txt"
if grep -E 'CFNetwork|Network\.framework|libcurl|WebKit' "$root/imports.txt"; then exit 1; fi
if grep -nE 'URLSession|NSURLConnection|NWConnection|https?://|WKWebView|WebSocket|socket\(' macos/*.{swift,m}; then exit 1; fi
codesign --force --sign - --timestamp=none "$app"
codesign --verify --strict --verbose=2 "$app"
"$bin" --cached-hid | plutil -lint -- -
"$bin" --smoke

ditto -c -k --keepParent --sequesterRsrc "$app" "$dist/VoltPerch-v0.1.0-macOS-Universal.zip"
mkdir -p "$root/disk"
ditto "$app" "$root/disk/VoltPerch.app"
ln -sfn /Applications "$root/disk/Applications"
hdiutil create -quiet -ov -format UDZO -volname VoltPerch -srcfolder "$root/disk" \
    "$dist/VoltPerch-v0.1.0-macOS-Universal.dmg"
hdiutil verify "$dist/VoltPerch-v0.1.0-macOS-Universal.dmg"
git archive --format=zip --output="$dist/VoltPerch-source.zip" HEAD
(cd "$dist" && shasum -a 256 *.dmg *.zip > SHA256SUMS.txt && shasum -a 256 -c SHA256SUMS.txt)
