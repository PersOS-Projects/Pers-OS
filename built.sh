#!/usr/bin/env bash
# One command for a complete Pers Linux ISO: prerequisites, packages, ISO.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
cd "$root"

fail() {
    printf 'built.sh: %s\n' "$*" >&2
    exit 1
}

[[ -r VERSION ]] || fail "run built.sh from the Pers-OS repository."
command -v pacman >/dev/null || fail 'Pers Linux builds on Arch Linux: pacman was not found.'
prerequisites=(archiso base-devel cmake ninja qt6-base kglobalaccel grub librsvg ttf-dejavu xorg-xcursorgen gnupg rsync)

if [[ $EUID -eq 0 ]]; then
    privileged=(pacman)
else
    command -v sudo >/dev/null || fail "install sudo, or run this as root: su -c '$root/built.sh'"
    sudo -v || fail "this build needs root for mkarchiso: add your user to sudoers, or run it as root: su -c '$root/built.sh'"
    privileged=(sudo pacman)
fi

free_kib=$(df -Pk "$root" | awk 'NR==2 {print $4}')
if (( free_kib < 16 * 1024 * 1024 )); then
    printf 'built.sh: warning: %d GiB free, the build needs about 16 GiB.\n' "$(( free_kib / 1024 / 1024 ))" >&2
fi

echo 'Installing the build prerequisites...'
"${privileged[@]}" -S --needed --noconfirm "${prerequisites[@]}"

echo 'Building the native apps, the Calamares package and the ISO...'
bash "$root/build.sh"

iso=$(cd "$root/out" && ls -t pers-linux-*.iso 2>/dev/null | head -1 || true)
[[ -n $iso ]] || fail 'the build finished without an ISO in out/'
printf '\nISO: %s/out/%s\n' "$root" "$iso"
printf 'SHA256: %s\n' "$(sha256sum "$root/out/$iso" | cut -d' ' -f1)"
