#!/usr/bin/env bash
# The Store GUI and its runtime packages must remain desktop-independent.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
binary=${1:?Usage: test-store-desktops.sh STORE_BINARY}
entry="$root/overlay/usr/share/applications/pers-store.desktop"
if grep -Eq '^(OnlyShowIn|NotShowIn)=' "$entry"; then
    echo 'Store must remain visible on every desktop.' >&2
    exit 1
fi
# All of these are common packages and must survive the installer selection.
source "$root/overlay/usr/share/pers/desktop-packages.sh"
for package in pacman-contrib fakeroot polkit-kde-agent qt6-wayland; do
    grep -Fxq "$package" "$root/packages.txt"
    for selection in "${desktop_packages[@]}" "${login_packages[@]}"; do
        if [[ " $selection " == *" $package "* ]]; then
            echo "Store runtime package $package must not be pruned with a desktop." >&2
            exit 1
        fi
    done
done
for desktop in KDE GNOME COSMIC XFCE Hyprland Cinnamon MATE LXQt; do
    env QT_QPA_PLATFORM=offscreen XDG_CURRENT_DESKTOP="$desktop" "$binary" --self-test
    echo "$desktop: Store UI and catalog smoke test passed."
done
