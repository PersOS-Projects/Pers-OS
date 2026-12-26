#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
helper="$root/overlay/usr/local/bin/pers-enable-multilib"
printf '[options]\nSigLevel = Required DatabaseOptional\n#[multilib]\n#Include = /etc/pacman.d/mirrorlist\n' > "$tmp/pacman.conf"
bash "$helper" "$tmp/pacman.conf"
grep -Fx '[multilib]' "$tmp/pacman.conf"
grep -Fx 'Include = /etc/pacman.d/mirrorlist' "$tmp/pacman.conf"
cp "$tmp/pacman.conf" "$tmp/expected"
bash "$helper" "$tmp/pacman.conf"
cmp "$tmp/expected" "$tmp/pacman.conf"
for pkg in wine wine-mono wine-gecko steam umu-launcher lib32-gamemode lib32-mesa lib32-vulkan-intel lib32-vulkan-radeon lib32-vulkan-icd-loader; do
    grep -Fxq "$pkg" "$root/packages.txt"
done
for name in windows-games wine proton; do
    grep -q '^MimeType=.*application/x-ms-dos-executable;' "$root/overlay/usr/share/applications/pers-$name.desktop"
    grep -q '^Exec=pers-windows-games ' "$root/overlay/usr/share/applications/pers-$name.desktop"
done
echo 'Windows Games packaging checks passed.'
