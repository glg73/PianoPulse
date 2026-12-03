#!/bin/zsh
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
payload="${PIANOPULSE_PAYLOAD_DIR:-$root/Builds/CMakeLocal/PianoPulse_artefacts/Release}"
output="${1:-$root/Releases}"
name='PianoPulse Installer'
bundle="$output/$name.app"
[[ ! -e "$bundle" ]] || { print -u2 "Already exists: $bundle"; exit 1; }
for kind in Standalone AU VST3; do
  case "$kind" in Standalone) ext=app;; AU) ext=component;; VST3) ext=vst3;; esac
  [[ -d "$payload/$kind/PianoPulse.$ext" ]] || { print -u2 "Missing $kind payload"; exit 2; }
done
stage="$(mktemp -d /tmp/pianopulse-installer.XXXXXX)"
trap 'rm -rf "$stage"' EXIT
sdk="$(xcrun --show-sdk-path)"
for arch in arm64 x86_64; do
  xcrun swiftc -parse-as-library -O -target "$arch-apple-macos13.0" -sdk "$sdk" -framework SwiftUI -framework AppKit "$root/Installer/macOS/PianoPulseInstaller.swift" -o "$stage/$arch"
done
mkdir -p "$bundle/Contents/MacOS" "$bundle/Contents/Resources/Payloads"
lipo -create "$stage/arm64" "$stage/x86_64" -output "$bundle/Contents/MacOS/$name"
ditto "$root/Installer/macOS/Info.plist" "$bundle/Contents/Info.plist"
ditto "$root/Installer/macOS/AppIcon.icns" "$bundle/Contents/Resources/AppIcon.icns"
ditto "$root/Grafiche/PianoPulse_logo.png" "$bundle/Contents/Resources/PianoPulse_logo.png"
ditto "$root/Grafiche/Manrope-Variable.ttf" "$bundle/Contents/Resources/Manrope-Variable.ttf"
ditto "$root/Grafiche/LICENSE-Manrope-OFL.txt" "$bundle/Contents/Resources/LICENSE-Manrope-OFL.txt"
ditto "$root/LICENSE" "$bundle/Contents/Resources/LICENSE"
ditto "$root/THIRD_PARTY_NOTICES.md" "$bundle/Contents/Resources/THIRD_PARTY_NOTICES.md"
for spec in 'Standalone:app' 'AU:component' 'VST3:vst3'; do
  kind="${spec%%:*}"; ext="${spec#*:}"
  ditto "$payload/$kind/PianoPulse.$ext" "$bundle/Contents/Resources/Payloads/PianoPulse.$ext"
done
codesign --force --deep --sign "${PIANOPULSE_SIGNING_IDENTITY:--}" "$bundle"
codesign --verify --deep --strict "$bundle"
print "Created $bundle"
