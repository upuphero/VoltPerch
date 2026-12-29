#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=build/mac
app="$root/VoltPerch.app"
res="$app/Contents/Resources"
dist=dist/mac
mkdir -p "$root/VoltPerch.iconset" "$app/Contents/MacOS" "$res" "$dist"
sources=(macos/{Battery,Bluetooth,Monitor,Panel,main}.swift)
common=(-parse-as-library -swift-version 5 -import-objc-header macos/Bridge.h -I include -Xcc -Iinclude
        -framework SwiftUI -framework AppKit -framework CoreBluetooth -framework IOKit
        -framework GameController -framework ServiceManagement -framework UserNotifications)

resources() {
    cp macos/Info.plist "$app/Contents/"
    cp -R macos/zh-Hans.lproj "$res/"
    cp LICENSE NOTICE THIRD_PARTY_NOTICES.md "$res/"
    plutil -lint "$app/Contents/Info.plist" "$res/zh-Hans.lproj/InfoPlist.strings"
    xcrun swift --version
    xcrun swift macos/Icon.swift
    iconutil -c icns "$root/VoltPerch.iconset" -o "$res/VoltPerch.icns"
}

compile() {
    local arch="$1"
    echo "Compiling for $arch"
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
    xcrun swiftc "${common[@]}" -target "$target" -Osize -whole-module-optimization \
        "${sources[@]}" "${objects[@]}" -o "$root/$arch/VoltPerch"
}

# Capture only the main-thread stack of the synthetic test process if a
# hosted runner cannot finish an AppKit operation. Do not sample device I/O.
watch_ui() {
    "$@" &
    local pid=$!
    (
        sleep 12
        if kill -0 "$pid" 2>/dev/null; then
            sample "$pid" 1 -file "$root/ui-sample.txt" || true
            awk '/Call graph:/ {n = 180} n > 0 && /Thread_/ && !/main-thread/ {exit} n > 0 {print; n--}' "$root/ui-sample.txt"
        fi
    ) &
    local observer=$!
    local code=0
    wait "$pid" || code=$?
    kill "$observer" 2>/dev/null || true
    wait "$observer" 2>/dev/null || true
    return "$code"
}

test_native() {
    local arch
    arch="$(uname -m)"
    local target="$arch-apple-macosx13.0"
    xcrun swiftc "${common[@]}" -target "$target" -D TESTING \
        "${sources[@]}" macos/Tests.swift "$root/$arch/"*.o -o "$root/tests"
    echo "Running native parser, model and view tests"
    watch_ui "$root/tests"
}

bin="$app/Contents/MacOS/VoltPerch"
bundle() {
    lipo -create "$root/arm64/VoltPerch" "$root/x86_64/VoltPerch" -output "$bin"
    lipo "$bin" -verify_arch arm64 x86_64
    lipo -info "$bin"
    otool -L "$bin" | tee "$root/imports.txt"
    if grep -E 'CFNetwork|Network\.framework|libcurl|WebKit' "$root/imports.txt"; then exit 1; fi
    if grep -nE 'URLSession|NSURLConnection|NWConnection|https?://|WKWebView|WebSocket|socket\(' macos/*.{swift,m}; then exit 1; fi
    codesign --force --sign - --timestamp=none "$app"
    codesign --verify --strict --verbose=2 "$app"
}

smoke() {
    echo "Checking the passive HID reader"
    "$bin" --cached-hid | "$root/tests" --verify-hid
    echo "Opening the signed menu bar bundle"
    watch_ui "$bin" --smoke
}

package() {
    ditto -c -k --keepParent --sequesterRsrc "$app" "$dist/VoltPerch-v0.1.0-macOS-Universal.zip"
    mkdir -p "$root/disk"
    ditto "$app" "$root/disk/VoltPerch.app"
    ln -sfn /Applications "$root/disk/Applications"
    hdiutil create -quiet -ov -format UDZO -volname VoltPerch -srcfolder "$root/disk" \
        "$dist/VoltPerch-v0.1.0-macOS-Universal.dmg"
    hdiutil verify "$dist/VoltPerch-v0.1.0-macOS-Universal.dmg"
    git archive --format=zip --output="$dist/VoltPerch-source.zip" HEAD
    (cd "$dist" && shasum -a 256 *.dmg *.zip > SHA256SUMS.txt && shasum -a 256 -c SHA256SUMS.txt)
}

case "${1:-all}" in
    compile) resources; compile x86_64; compile arm64; bundle ;;
    test)    test_native ;;
    smoke)   smoke ;;
    package) package ;;
    all)     resources; compile x86_64; compile arm64; bundle; test_native; smoke; package ;;
    *)       echo "Unknown build stage" >&2; exit 2 ;;
esac
