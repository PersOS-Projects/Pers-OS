#!/usr/bin/env bash
set -euo pipefail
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
