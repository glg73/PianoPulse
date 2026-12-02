#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
version=1.0.0
app="${PIANOPULSE_LINUX_APP:-$root/Builds/LinuxMakefile/build/PianoPulse}"
vst3="${PIANOPULSE_LINUX_VST3:-$root/Builds/LinuxMakefile/build/PianoPulse.vst3}"
[[ -x "$app" && -d "$vst3" ]] || { echo 'Build Linux Release first; set PIANOPULSE_LINUX_APP and PIANOPULSE_LINUX_VST3 if needed.' >&2; exit 2; }
release="$root/Releases"
folder="$release/PianoPulse-$version-linux-x86_64"
[[ ! -e "$folder" && ! -e "$folder.tar.gz" ]] || { echo 'Release exists' >&2; exit 1; }
mkdir -p "$folder/bin" "$folder/vst3" "$folder/install" "$folder/share/applications" "$folder/share/icons/hicolor/512x512/apps"
cp "$app" "$folder/bin/PianoPulse"
cp -R "$vst3" "$folder/vst3/PianoPulse.vst3"
cp "$root/Installer/Linux/install.sh" "$folder/install/install.sh"
cp "$root/Installer/Linux/README.md" "$folder/README.md"
cp "$root/Installer/Linux/pianopulse.desktop" "$folder/share/applications/pianopulse.desktop"
cp "$root/Grafiche/PianoPulse_Icon.png" "$folder/share/icons/hicolor/512x512/apps/pianopulse.png"
cp "$root/LICENSE" "$folder/LICENSE"
cp "$root/THIRD_PARTY_NOTICES.md" "$folder/THIRD_PARTY_NOTICES.md"
cp "$root/Grafiche/LICENSE-Manrope-OFL.txt" "$folder/LICENSE-Manrope-OFL.txt"
tar -C "$release" -czf "$folder.tar.gz" "$(basename "$folder")"
if command -v sha256sum >/dev/null; then sha256sum "$folder.tar.gz" > "$release/PianoPulse-$version-linux-SHA256SUMS.txt"; else shasum -a 256 "$folder.tar.gz" > "$release/PianoPulse-$version-linux-SHA256SUMS.txt"; fi
echo "Created $folder.tar.gz"
