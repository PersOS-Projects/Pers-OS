#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
cd "$root"

check() {
    local path
    for path in build.sh built.sh build-iso.sh scripts/*.sh packaging/*/PKGBUILD overlay/usr/local/bin/* overlay/root/customize_airootfs.sh overlay/usr/share/pers/desktop-packages.sh; do
        bash -n "$path"
    done
    for path in VERSION packages.txt assets/logo.png assets/wallpaper.svg apps/welcome/main.cpp boot/grub/grub.cfg \
                overlay/usr/local/bin/pers-live-wallpaper overlay/usr/share/pers/live-wallpaper.py \
                overlay/etc/xdg/autostart/pers-live-wallpaper.desktop overlay/usr/share/applications/pers-wallpaper-motion.desktop \
                overlay/usr/share/plasma/wallpapers/ir.perslinux.motion/metadata.json \
                overlay/usr/share/plasma/wallpapers/ir.perslinux.motion/contents/config/main.xml \
                overlay/usr/share/plasma/wallpapers/ir.perslinux.motion/contents/ui/main.qml \
                assets/wallpapers/PersPurple.svg assets/wallpapers/PersBlue.svg assets/wallpapers/PersMilkyWay.svg \
                apps/welcome/calculator.cpp overlay/usr/share/applications/pers-calculator.desktop apps/welcome/emojys.cpp apps/welcome/emojis.tsv apps/welcome/keys.cpp assets/cursors/arrow.svg overlay/etc/skel/.config/kcminputrc \
                packaging/pers-color-emoji/{PKGBUILD,font.py,render.cpp,ARTWORK.txt} overlay/etc/fonts/conf.d/70-pers-emoji.conf \
                overlay/etc/environment overlay/etc/skel/.config/alacritty/alacritty.toml overlay/etc/skel/.config/hypr/hyprland.lua overlay/etc/skel/.config/xfce4/xfconf/xfce-perchannel-xml/xsettings.xml \
                overlay/etc/skel/.config/gtk-3.0/settings.ini overlay/etc/skel/.config/gtk-4.0/settings.ini \
                apps/welcome/store.cpp apps/welcome/store-catalog.h apps/welcome/store-art.h overlay/usr/share/applications/pers-store.desktop overlay/usr/local/bin/pers-store-transaction overlay/usr/share/pers/store-mirrors.py overlay/usr/share/pers/store-nvidia.py overlay/usr/share/pers/nvidia-pci.tsv overlay/usr/share/polkit-1/actions/ir.perslinux.store.policy \
                apps/welcome/fonts.cpp overlay/usr/share/applications/pers-fonts.desktop overlay/etc/fonts/conf.d/99-pers-font-preferences.conf overlay/etc/fonts/conf.d/69-pers-vazirmatn.conf \
                apps/welcome/apple-emoji-font.h scripts/stage-apple-emoji.sh \
                overlay/usr/share/pers/settings-actions.py overlay/etc/pacman.d/hooks/95-performance-settings.hook \
                apps/welcome/performance.cpp overlay/etc/fish/conf.d/pers-performance.fish overlay/usr/share/applications/pers-performance.desktop \
                apps/welcome/windows-games.cpp overlay/usr/local/bin/pers-enable-multilib \
                overlay/usr/share/applications/pers-windows-games.desktop overlay/usr/share/applications/pers-wine.desktop overlay/usr/share/applications/pers-proton.desktop \
                overlay/usr/share/applications/pers-terminal.desktop \
                overlay/usr/share/pers/hyprland.conf overlay/usr/share/pers/hyprland.lua overlay/usr/share/pers/hyprland-bindings.lua overlay/usr/share/pers/alacritty.toml overlay/usr/share/pers/uwsm-env overlay/usr/share/pers/hyprpaper.conf overlay/usr/share/pers/hyprlock.conf overlay/usr/share/pers/hyprland-bindings.conf \
                overlay/etc/calamares/settings.conf overlay/etc/calamares/branding/pers/branding.desc \
                overlay/etc/calamares/branding/pers/stylesheet.qss \
                overlay/etc/calamares/modules/pers-desktop.conf packaging/calamares/persdesktop/DesktopViewStep.cpp \
                packaging/calamares/persdesktop/CMakeLists.txt packaging/calamares/mount-selinux.patch scripts/check-installer-abi.sh \
                overlay/usr/local/bin/pers-repair-xfce ; do
        [[ -s $path ]] || { echo "Missing $path" >&2; return 1; }
    done
    bash scripts/test-installer-abi.sh
    [[ $(< VERSION) =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
    echo "Pers Linux source checks passed."
}
check
iso_only=0
case ${1:-} in
    --check) exit 0 ;;
    "") ;;
    --iso-only)
        (( $# == 1 )) || { echo "Usage: $0 [--check|--iso-only]" >&2; exit 2; }
        iso_only=1
        ;;
    *) echo "Usage: $0 [--check|--iso-only]" >&2; exit 2 ;;
esac
if [[ $EUID != 0 ]]; then
    font_env=()
    if [[ -n ${PERS_BUNDLE_APPLE_EMOJI:-} ]]; then
        font_env+=(--preserve-env=PERS_BUNDLE_APPLE_EMOJI)
    fi
    if [[ -n ${PERS_EMOJI_FONT:-} ]]; then
        font_env+=(--preserve-env=PERS_EMOJI_FONT)
    fi
    if (( iso_only )); then
        # ISO-only consumes existing artifacts without changing package versions.
        exec sudo "${font_env[@]}" bash "$0" --iso-only
    fi
    # Upgrade Arch first so Calamares is compiled against the same ABI that
    # mkarchiso will install. Package compilation itself remains unprivileged.
    sudo pacman -Syu --needed --noconfirm archlinux-keyring
    bash scripts/build-dependencies.sh
    exec sudo "${font_env[@]}" bash "$0" --iso-only
fi
command -v mkarchiso >/dev/null
command -v rsvg-convert >/dev/null || { echo 'Install librsvg on the Archiso build host.' >&2; exit 1; }
command -v grub-mkfont >/dev/null
command -v xcursorgen >/dev/null || { echo 'Install xorg-xcursorgen on the Archiso build host.' >&2; exit 1; }
# Keep the host fully synchronized with the repositories before building
# Calamares. The package and mkarchiso must see the same kpmcore ABI.
if (( ! iso_only )); then
    pacman -Syu --needed --noconfirm archlinux-keyring
    bash overlay/usr/local/bin/pers-pacman-keys
fi
version=$(< VERSION)
repo="$root/build/repo"
shopt -s nullglob
packages=("$repo"/calamares-[0-9]*.pkg.tar.zst)

# makepkg refuses to run as root, so a root invocation without prepared
# artifacts hands the unprivileged part to the repository's owner.
build_unprivileged() {
    local owner home dependency dependencies=()
    owner=$(stat -c %U "$root")
    if [[ $owner == root ]]; then
        echo 'makepkg cannot run as root: run ./build.sh as a normal user, or clone the repository as one.' >&2
        exit 1
    fi
    home=$(getent passwd "$owner" | cut -d: -f6)
    echo "Building the native apps and Calamares package as $owner..."
    mapfile -t dependencies < <(
        for recipe in "$root"/packaging/{calamares,pers-color-emoji}/PKGBUILD; do
            bash -c 'source "$1" >/dev/null 2>&1; printf "%s\n" "${depends[@]}" "${makedepends[@]}"' _ "$recipe"
        done | sort -u
    )
    dependencies+=(cmake ninja qt6-base kglobalaccel)
    pacman -S --needed --noconfirm "${dependencies[@]}"
    if [[ -d $root/build ]]; then
        chown -R -- "$owner" "$root/build"
    fi
    install -d -o "$owner" "$root/build"
    runuser -u "$owner" -- env HOME="$home" bash "$root/scripts/build-dependencies.sh" "$root/build"
    packages=("$repo"/calamares-[0-9]*.pkg.tar.zst)
}

if (( ! iso_only )); then
    # Rebuild on every full ISO build. A package left in build/ may target an
    # older kpmcore SONAME than the packages mkarchiso currently installs.
    build_unprivileged
fi
(( ${#packages[@]} == 1 )) || { echo 'Build exactly one Calamares package using make packages.' >&2; exit 1; }
emoji_packages=("$repo"/pers-color-emoji-*.pkg.tar.zst)
(( ${#emoji_packages[@]} == 1 )) || { echo 'Build Pers Color Emoji using make packages.' >&2; exit 1; }
# Refuse legacy artifacts that do not capture Calamares' kpmcore runtime.
kpmcore_archives=("$repo"/kpmcore-*.pkg.tar.zst)
(( ${#kpmcore_archives[@]} == 1 )) || {
    echo 'Missing captured kpmcore runtime. Run make packages again, then make iso-only.' >&2
    exit 1
}
installer_pkginfo=$(bsdtar -xOf "${packages[0]}" .PKGINFO)
source scripts/check-installer-abi.sh
# Detect old artifacts and a stale build host before staging any ISO files.
check_installer_abi "$installer_pkginfo" pacman
installer_kpmcore=$(sed -n 's/^depend = kpmcore=//p' <<< "$installer_pkginfo")
runtime_kpmcore=$(bsdtar -xOf "${kpmcore_archives[0]}" .PKGINFO | sed -n 's/^pkgver = //p')
if [[ -z $installer_kpmcore || $installer_kpmcore != "$runtime_kpmcore" ]]; then
    echo 'Calamares and captured kpmcore versions differ. Run make packages again.' >&2
    exit 1
fi
[[ -x $root/build/native/pers-welcome ]] || { echo 'Build the C++ welcome app using make packages.' >&2; exit 1; }
[[ -x $root/build/native/pers-keys ]] || { echo 'Build Pers FastKeys using make packages.' >&2; exit 1; }
[[ -x $root/build/native/pers-emojys ]] || { echo "Build Emojy's using make packages." >&2; exit 1; }
[[ -x $root/build/native/pers-calculator ]] || { echo "Build Pers Calculator using make packages." >&2; exit 1; }
[[ -x $root/build/native/pers-performance ]] || { echo "Build Performance using make packages." >&2; exit 1; }
[[ -x $root/build/native/pers-fonts ]] || { echo "Build Fonts using make packages." >&2; exit 1; }
[[ -x $root/build/native/pers-windows-games ]] || { echo "Build Windows Games using make packages." >&2; exit 1; }
[[ -x $root/build/native/pers-store ]] || { echo "Build Store using make packages." >&2; exit 1; }
mkdir -p build out
work=$(mktemp -d "$root/build/iso.XXXXXX")
profile="$work/profile"
mkdir "$profile"
mkdir "$work/pacman-cache"
echo "Staging the installed official Archiso releng profile: $profile"
cp -a /usr/share/archiso/configs/releng/. "$profile/"
cp -a overlay/. "$profile/airootfs/"
bash overlay/usr/local/bin/pers-enable-multilib "$profile/pacman.conf"

# Releng uses Zsh for its recovery account. Keep root on a POSIX-compatible
# shell before dropping Zsh from the image. Desktop accounts use Fish.
if [[ -f $profile/airootfs/etc/passwd ]]; then
    sed -i -E '/^root:/s@:[^:]*$@:/usr/bin/bash@' "$profile/airootfs/etc/passwd"
fi
rm -f -- "$profile/airootfs/root/.zlogin" "$profile/airootfs/root/.zshrc"

# Do not reuse stale package archives from the host cache during pacstrap.
printf '\n[options]\nCacheDir = %s\n\n' "$work/pacman-cache" >> "$profile/pacman.conf"

# Keep the stock Archiso login message out of GDM and the installed system.
install -m644 /dev/null "$profile/airootfs/etc/motd"

# The live UEFI loader is GRUB; legacy BIOS retains the official Syslinux loader.
# Render the exact desktop artwork to real bootloader-compatible PNGs.
mkdir -p "$profile/grub"
install -m644 boot/grub/grub.cfg "$profile/grub/grub.cfg"
rsvg-convert -w 1920 -h 1080 -o "$profile/grub/pers-wallpaper.png" assets/wallpaper.svg
rsvg-convert -w 640 -h 480 -o "$profile/syslinux/splash.png" assets/wallpaper.svg
font=/usr/share/fonts/TTF/DejaVuSans.ttf
[[ -r $font ]] || { echo 'Install ttf-dejavu on the build host.' >&2; exit 1; }
grub-mkfont -s 20 -o "$profile/grub/pers.pf2" "$font"
grub-script-check "$profile/grub/grub.cfg"

# Keep the official Archiso boot layout and its arch/ image path.
sed -i -E 's/^iso_name=.*/iso_name="pers-linux"/;s/^iso_label=.*/iso_label="PERS_LINUX"/;s/^iso_publisher=.*/iso_publisher="Pers Linux"/;s/^iso_application=.*/iso_application="Pers Linux Live"/;s/^airootfs_image_type=.*/airootfs_image_type="squashfs"/;s/^airootfs_image_tool_options=.*/airootfs_image_tool_options=("-comp" "zstd" "-Xcompression-level" "15" "-b" "1M")/' "$profile/profiledef.sh"
sed -i "s/^iso_version=.*/iso_version=\"$version\"/" "$profile/profiledef.sh"
sed -i 's/uefi\.systemd-boot/uefi.grub/g' "$profile/profiledef.sh"
while IFS= read -r -d '' cfg; do
    sed -i 's/Arch Linux/Pers Linux/g' "$cfg"
done < <(find "$profile" -type f \( -name '*.cfg' -o -path '*/loader/entries/*.conf' \) -print0)

cat packages.txt >> "$profile/packages.x86_64"
source overlay/usr/share/pers/desktop-packages.sh
printf '%s\n' "${desktop_packages[@]}" "${login_packages[@]}" | tr ' ' '\n' >> "$profile/packages.x86_64"
printf '\ncalamares\n' >> "$profile/packages.x86_64"
awk 'NF && $1 !~ /^#/ && $1 != "cloud-init" && $1 != "zsh" && !seen[$1]++ {print $1}' "$profile/packages.x86_64" > "$work/package-list"
install -m644 "$work/package-list" "$profile/packages.x86_64"
[[ -s $repo/pers.db.tar.gz ]] || { echo 'Missing local repository database pers.db.tar.gz' >&2; exit 1; }
# The local Pers repository is unsigned, so it needs no Pers key, keyring or
# keyserver. Official Arch packages keep their own signatures and keyring.
# Prefer the captured installer runtime over changing mirror versions.
# Include the original configuration after our repository, preserving options.
cp "$profile/pacman.conf" "$work/arch.pacman.conf"
# Use a private sync database, not the host database. Verify the actual ISO
# mirror versions as well; Arch can update while an installer is being built.
mkdir -p "$work/abi-db"
abi_pacman=(pacman --config "$work/arch.pacman.conf" --dbpath "$work/abi-db" --logfile "$work/abi-pacman.log")
"${abi_pacman[@]}" -Sy --noconfirm
check_installer_abi "$installer_pkginfo" "${abi_pacman[@]}"
printf '[options]\n\n[pers]\nSigLevel = Never\nServer = file://%s\n\nInclude = %s\n' \
    "$repo" "$work/arch.pacman.conf" > "$profile/pacman.conf"

image="$profile/airootfs"
mkdir -p "$image/usr/share/pixmaps" "$image/etc/calamares/branding/pers" \
    "$image/usr/share/wallpapers/Pers/contents/images" "$image/usr/bin" \
    "$image/etc/systemd/system/graphical.target.wants" "$image/etc/systemd/system/multi-user.target.wants" \
    "$image/etc/sudoers.d"
install -Dm644 overlay/etc/os-release "$image/usr/share/pers/os-release"
rm -f -- "$image/etc/os-release"
install -m644 assets/logo.png "$image/usr/share/pixmaps/pers-linux.png"
install -m644 assets/logo.png "$image/etc/calamares/branding/pers/logo.png"
rsvg-convert -w 320 -h 180 -o "$image/etc/calamares/branding/pers/mountains.png" assets/wallpaper.svg
install -m644 assets/wallpaper.svg "$image/usr/share/wallpapers/Pers/contents/images/3840x2160.svg"
rsvg-convert -w 3840 -h 2160 -o "$image/usr/share/wallpapers/Pers/contents/images/3840x2160.png" assets/wallpaper.svg
# Render the desktop variants and expose a shared directory for wallpaper pickers.
for name in Pers PersPurple PersBlue PersMilkyWay; do
    wallpaper_dir="$image/usr/share/wallpapers/$name/contents/images"
    if [[ $name != Pers ]]; then
        install -d -m755 "$wallpaper_dir"
        rsvg-convert -w 3840 -h 2160 -o "$wallpaper_dir/3840x2160.png" "assets/wallpapers/$name.svg"
    fi
    # Calamares displays picture slides at their original pixel size.
    slide=assets/wallpaper.svg
    if [[ $name != Pers ]]; then slide="assets/wallpapers/$name.svg"; fi
    rsvg-convert -w 560 -h 315 -o "$image/etc/calamares/branding/pers/$name.png" "$slide"
    install -d -m755 "$image/usr/share/backgrounds/pers"
    ln -s "../../wallpapers/$name/contents/images/3840x2160.png" "$image/usr/share/backgrounds/pers/$name.png"
done
# Expose the additional Pers wallpapers to the other desktop pickers too.
for name in PersGreen{Arcade,Citrine,Contour,Facet,Halo,Lattice,Satin,Signal}; do
    [[ -s "$image/usr/share/wallpapers/$name/contents/images/1920x1080.jpg" ]]
    ln -s "../../wallpapers/$name/contents/images/1920x1080.jpg" "$image/usr/share/backgrounds/pers/$name.jpg"
done
install -Dm644 "$profile/grub/pers-wallpaper.png" "$image/usr/share/pers/boot/wallpaper.png"
install -m755 build/native/pers-welcome "$image/usr/bin/pers-welcome"
install -m755 build/native/pers-keys "$image/usr/bin/pers-keys"
install -m755 build/native/pers-emojys "$image/usr/bin/pers-emojys"
install -m755 build/native/pers-calculator "$image/usr/bin/pers-calculator"
install -m755 build/native/pers-performance "$image/usr/bin/pers-performance"
install -m755 build/native/pers-fonts "$image/usr/bin/pers-fonts"
install -m755 build/native/pers-store "$image/usr/bin/pers-store"
install -m755 build/native/pers-windows-games "$image/usr/bin/pers-windows-games"
install -Dm644 overlay/usr/share/applications/pers-fonts.desktop \
    "$image/usr/share/plasma/systemsettings/externalmodules/pers-fonts.desktop"
install -Dm644 overlay/usr/share/applications/pers-performance.desktop \
    "$image/usr/share/plasma/systemsettings/externalmodules/pers-performance.desktop"
# Include the exact font in local ISO builds, outside the global font directories.
case ${PERS_BUNDLE_APPLE_EMOJI:-1} in
    1) bash scripts/stage-apple-emoji.sh "$image" "${PERS_EMOJI_FONT:-}" ;;
    0) echo "Public ISO: Emojy's will fetch its pinned font on first use." ;;
    *) echo 'PERS_BUNDLE_APPLE_EMOJI must be 0 or 1.' >&2; exit 1 ;;
esac
bash scripts/build-cursors.sh "$image/usr/share/icons/PersCursor"
printf '%%wheel ALL=(ALL:ALL) ALL\n' > "$image/etc/sudoers.d/10-pers-wheel"
printf 'perslinux\n' > "$image/etc/hostname"
if [[ -f $image/etc/shadow ]]; then
    sed -i 's/^root:[^:]*:/root:!:/' "$image/etc/shadow"
fi

system="$image/etc/systemd/system"
ln -sfn /usr/lib/systemd/system/sddm.service "$system/display-manager.service"
ln -sfn /usr/lib/systemd/system/NetworkManager.service "$system/multi-user.target.wants/NetworkManager.service"
ln -sfn /usr/lib/systemd/system/switcheroo-control.service "$system/graphical.target.wants/switcheroo-control.service"
ln -sfn /etc/systemd/system/pers-live.service "$system/graphical.target.wants/pers-live.service"
ln -sfn /etc/systemd/system/pers-boot-check.service "$system/graphical.target.wants/pers-boot-check.service"
ln -sfn /usr/lib/systemd/system/graphical.target "$system/default.target"
# NetworkManager owns network interfaces; don't start conflicting releng units.
rm -f -- "$system/getty@tty1.service.d/autologin.conf" \
    "$system/multi-user.target.wants/sshd.service" \
    "$system/multi-user.target.wants/iwd.service" \
    "$system/multi-user.target.wants/systemd-networkd.service" \
    "$system/network-online.target.wants/systemd-networkd-wait-online.service" \
    "$system/sockets.target.wants/systemd-networkd.socket" \
    "$system/dbus-org.freedesktop.network1.service" \
    "$system/cloud-init.target.wants/cloud-config.service" \
    "$system/cloud-init.target.wants/cloud-final.service" \
    "$system/cloud-init.target.wants/cloud-init-local.service" \
    "$system/cloud-init.target.wants/cloud-init-main.service" \
    "$system/cloud-init.target.wants/cloud-init-network.service"
while IFS= read -r -d '' path; do
    printf '\nfile_permissions["%s"]="0:0:755"\n' "${path#"$image"}" >> "$profile/profiledef.sh"
done < <(find "$image/usr/local/bin" -type f -name 'pers-*' -print0)
printf '\nfile_permissions["/usr/bin/pers-welcome"]="0:0:755"\nfile_permissions["/etc/sudoers.d/10-pers-wheel"]="0:0:440"\n' >> "$profile/profiledef.sh"
printf '\nfile_permissions["/usr/bin/pers-keys"]="0:0:755"\n' >> "$profile/profiledef.sh"
printf '\nfile_permissions["/usr/bin/pers-performance"]="0:0:755"\n' >> "$profile/profiledef.sh"
printf '\nfile_permissions["/usr/bin/pers-fonts"]="0:0:755"\n' >> "$profile/profiledef.sh"
printf '\nfile_permissions["/usr/bin/pers-store"]="0:0:755"\n' >> "$profile/profiledef.sh"
printf '\nfile_permissions["/usr/bin/pers-windows-games"]="0:0:755"\n' >> "$profile/profiledef.sh"
printf '\nfile_permissions["/usr/share/pers/store-mirrors.py"]="0:0:644"\nfile_permissions["/usr/share/pers/store-nvidia.py"]="0:0:644"\nfile_permissions["/usr/share/pers/nvidia-pci.tsv"]="0:0:644"\n' >> "$profile/profiledef.sh"
printf '\nfile_permissions["/root/customize_airootfs.sh"]="0:0:755"\n' >> "$profile/profiledef.sh"
printf '\nfile_permissions["/usr/bin/pers-emojys"]="0:0:755"\nfile_permissions["/usr/bin/pers-calculator"]="0:0:755"\n' >> "$profile/profiledef.sh"
bash -n "$profile/profiledef.sh"
# Explicitly select the configuration that adds the local [pers] repository.
# mkarchiso otherwise defaults to the host /etc/pacman.conf.
mkarchiso -v -C "$profile/pacman.conf" -w "$work/work" -o "$work/out" "$profile"
images=("$work"/out/*.iso)
(( ${#images[@]} == 1 )) || { echo 'Expected exactly one ISO.' >&2; exit 1; }
mv -f -- "${images[0]}" "$root/out/"
name=$(basename "${images[0]}")
(cd "$root/out" && sha256sum "$name" > SHA256SUMS)
echo "ISO ready: $root/out/$name"
