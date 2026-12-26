#!/usr/bin/env bash
set -euo pipefail
# Fail before packing an ISO if Calamares cannot load its runtime libraries.
# Run in the target root, not on the build host, to check the actual image.
ldconfig
# The installed system needs the same signed multilib repositories as the ISO build.
bash /usr/local/bin/pers-enable-multilib /etc/pacman.conf
pacman -Q calamares kpmcore boost-libs python yaml-cpp qt6-base qt6-declarative
shopt -s nullglob
installer_libraries=(/usr/lib/libcalamares*.so* /usr/lib/calamares/modules/*/*.so)
for binary in /usr/bin/calamares "${installer_libraries[@]}"; do
    if ! linkage=$(LC_ALL=C ldd "$binary" 2>&1) || [[ $linkage == *"not found"* ]]; then
        printf 'Installer runtime dependency failure: %s\n%s\n' "$binary" "$linkage" >&2
        echo 'Rebuild Calamares against the current Arch package snapshot (make packages, then make iso-only).' >&2
        exit 1
    fi
done
QT_QPA_PLATFORM=offscreen /usr/bin/calamares --version
# Run after the distribution packages have installed their default files.
install -m644 /usr/share/pers/os-release /usr/lib/os-release
ln -sfn ../usr/lib/os-release /etc/os-release
passwd -l root
# Bake a populated pacman keyring into the image: the Arch master keys travel
# with the ISO, so signature checks work live without any keyserver.
/usr/local/bin/pers-pacman-keys
# Compile the greeter profile before the filesystem is packed into the ISO.
dconf update
for theme in org.kde.breeze.desktop org.kde.breezedark.desktop; do
    defaults="/usr/share/plasma/look-and-feel/$theme/contents/defaults"
    if [[ -f $defaults ]]; then
        kwriteconfig6 --file "$defaults" --group Wallpaper --key Image Pers
    fi
done
# The initial package transaction runs before the overlay's pacman hooks exist.
/usr/bin/python -I /usr/share/pers/settings-actions.py
