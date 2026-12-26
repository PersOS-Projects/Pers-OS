# Pers Linux 0.2.0

![Pers Linux logo](assets/logo.png)

An independent Arch Linux-based desktop distribution with a KDE Plasma live session, green mountain artwork, and an English welcome screen built with C++17 and Qt 6. It uses real Linux packages, not a simulated desktop or custom kernel. Calamares provides graphical disk installation; Pers owns its branding, welcome app, live-session configuration, and build tooling.

## Live session

- Username: `perslinux`
- Password: `perslinux` (live media only; no root login or SSH server enabled).
- KDE Plasma Wayland, Breeze Dark, Persian and English locales, Firefox, Dolphin, Konsole, Kate, GCC/G++, Git and Fastfetch.
- **[Store](docs/store.md):** browse and search Arch repositories, install or remove packages, download to the package cache, and apply system updates through a graphical interface.
- Fish is the default shell for the live desktop account and users created by Calamares.
- **Wallpapers:** all twelve Pers wallpapers have optional looping motion, including Milky Way and the eight green designs. Choose a Pers image in your wallpaper picker. Search for **Toggle Wallpaper Motion** to switch animation off or on. Motion pauses automatically while GameMode is active.
- **Boot branding:** the green mountain wallpaper appears in the live UEFI GRUB menu, legacy BIOS Syslinux menu and the installed system's GRUB menu.
- **FastKey (Super / Windows key):** `FastKey+K` opens the cheatsheet, `FastKey+W` closes the active window, `FastKey+Return` opens Konsole, and `FastKey+B` opens Firefox. The window overview moves to `FastKey+O`; regular KDE lock and window switch shortcuts remain available.
- **Pers Cursor:** an original macOS-inspired black pointer with a white outline, matching hand, text, crosshair and resize cursors, and Breeze fallback shapes.
- Choose **Install Pers Linux** or **Try without installing** on the English welcome screen. Calamares opens in English and retains its own language and locale settings.
- The **Desktop and Login** page lets you choose KDE Plasma (default), COSMIC, GNOME, Hyprland, or XFCE, plus Plasma Login Manager (default), SDDM, GDM, or COSMIC Greeter. These choices work from the bundled ISO packages. Calamares removes itself from the installed system before finishing.
- Installed users choose their own username and password. Back up files; partitioning can erase disks. Start with an empty VM disk of at least 20 GB.

## Build from source

On Arch Linux, one command builds everything:

```bash
./built.sh
```

It updates Arch packages first, compiles the native apps and Calamares as your own user, then runs mkarchiso against that same package set. This keeps the installer’s kpmcore ABI aligned with the ISO. It asks for your password for the system update and ISO build; run it as root (`su -c './built.sh'`) on a machine where sudo is not set up.

The individual steps are still available:

```bash
make check
make packages   # builds using your current Arch package set + C++ welcome and shortcut tests
make iso        # updates Arch, rebuilds Calamares/native apps, then creates the ISO
make iso-only   # uses existing build/ artifacts; rebuild them after Arch package updates
```

`./build-iso.sh` (or `make iso-only`) compiles nothing at all: it requires the native apps and the Calamares package already in `build/`, then runs only the Archiso step, so a rebuild after an ISO-side change takes minutes instead of a full compile. `./built.sh` remains the one-command path from a clean clone.

pacman keys need no setup and no keyserver: `build.sh` refreshes `archlinux-keyring` and trusts the official Arch master keys on the build host, `overlay/usr/local/bin/pers-pacman-keys` bakes a populated keyring into the live image, and the installer re-runs it in the installed system. Only the local `[pers]` repository is unsigned (`SigLevel = Never`).

Running `./build.sh` as root works too: it installs the missing build dependencies and compiles the packages as the repository's owner (makepkg never runs as root), then runs mkarchiso.

Calamares records its exact build-time kpmcore version, and `make packages` stores that official package beside Calamares in `build/repo/`. `make iso-only` rejects older artifacts without a matching runtime. After updating this build tooling, run `make packages` again before `make iso-only`. The image customization step checks Calamares and its modules with `ldd` inside the image and runs `calamares --version`; missing shared libraries stop the build before ISO compression.

The Calamares recipe downloads a pinned upstream release with SHA-256 verification. Dependencies are obtained from Arch's signed official repositories. The ISO generator stages the installed Archiso releng profile in a fresh directory, preserving BIOS and UEFI support, and adds Pers packages and assets. ISO and SHA256SUMS appear in `out/`.

## Package trust and signing

Arch packages keep their original signatures and the official Arch keyring, so the ISO is built and installed with Arch's own trust chain. The locally built Calamares package and the local `[pers]` repository are unsigned: `build.sh` adds that repo to the build's `pacman.conf` with `SigLevel = Never`, and the ISO ships no Pers key, keyring or keyserver. `pacman-key --populate archlinux` during the first-boot install is the only keyring setup.

Nothing to generate, upload or back up: there is no Pers signing key and no key server to run. If you later want signatures on your own repository, add a key under your control and raise `SigLevel` for `[pers]` only — official Arch trust stays untouched either way.

To run the no-disk QEMU live smoke check, install `qemu-desktop` and run:

```bash
make boot-test ISO=out/pers-linux-0.2.0-x86_64.iso
# UEFI: set OVMF_CODE and OVMF_VARS for your host if the standard paths differ.
make boot-test ISO=out/pers-linux-0.2.0-x86_64.iso BOOT_MODE=uefi
```

## CI and ISO downloads

Every push to main builds the C++ app and Calamares, creates an ISO, verifies its checksum, and boots it in BIOS and UEFI QEMU. After those checks pass, Actions uploads one raw `.iso` artifact for direct download (no ZIP and no parts). The artifact link in the successful run summary requires GitHub sign-in and is retained for 7 days. A rolling `iso-latest` release remains available as a longer-term mirror, but its large ISO is split into parts under GitHub's 2 GiB release-asset limit.

For the direct single-file download, open the [latest ISO workflow runs](https://github.com/PersOS-Projects/Pers-OS/actions/workflows/iso.yml), select the latest successful run, and click its ISO artifact. For the release mirror, download all ISO parts from the [`iso-latest` release](https://github.com/PersOS-Projects/Pers-OS/releases/tag/iso-latest), then verify and join them:

```sh
sha256sum --check PARTS_SHA256SUMS
cat pers-linux-*.iso.part-* > pers-linux.iso
sha256sum --check SHA256SUMS
```

The release also carries `SHA256SUMS`, `SOURCE_COMMIT` and `boot-logs.zip` with both QEMU serial logs.

- [Builds and logs](https://github.com/PersOS-Projects/Pers-OS/actions)
- [Latest ISO workflow runs](https://github.com/PersOS-Projects/Pers-OS/actions/workflows/iso.yml)
- [Longer-term release mirror](https://github.com/PersOS-Projects/Pers-OS/releases/tag/iso-latest)

## Layout

- `apps/welcome/` — original C++17 / Qt Widgets welcome application
- `packaging/calamares/` — pinned package recipe
- `overlay/` — Pers Linux desktop, installer branding, services and identity
- `assets/` — custom logo and vector wallpaper
- `build.sh` — Archiso profile assembly, ISO and checksum
- `scripts/` — package compilation and real VM boot test

## Status

Experimental. The automated test validates live boot, not disk installation, firmware coverage or all hardware. Test installation in a disposable virtual machine before distributing it or using physical disks. Secure Boot signing is not yet provided.

Pers Linux is built on Arch Linux, KDE and Calamares. The independent ISO/CI structure is inspired by other Arch-based community projects, including Kian OS, but does not vendor Kian OS source code.

### Windows games (Wine and Proton)

Pers OS includes Wine, Wine Mono/Gecko, Steam, umu-launcher and 32-bit graphics
support on every supported desktop. No Store download is needed. Open
**Windows Games** from the app menu or **Performance → Gaming → Launch Windows
game**, or open a Windows `.exe` with Windows Games in the file manager.

Choose GE-Proton for games or Wine for applications and older games, select
the executable and press **Launch game**. The first Proton launch downloads
the Proton build and its Linux runtime using umu; an internet connection and
free disk space are required. Steam users can enable compatibility in Steam
Settings and select Proton from a game's Properties → Compatibility.

Each game has a separate Wine or Proton prefix under
`~/.local/share/pers-windows-games/prefixes/` (or the configured XDG data
directory). Use the same profile name for setup and game executables that
need to share a prefix. GameMode and discrete GPU selection are optional.
Install a compatible NVIDIA driver on NVIDIA systems before playing. Game
compatibility, anti-cheat support and FPS vary by hardware and game; the
launcher does not reduce texture quality or bypass anti-cheat.

### Animated Pers wallpapers

Plasma uses a native wallpaper plugin for smooth pan, zoom and breathing light.
GNOME uses native crossfades through cached frames. XFCE and COSMIC use a
low-rate sequence of native backgrounds (one frame per second), retaining
desktop icons and panels rather than placing a video window over the desktop.
The original images remain unchanged and other wallpapers are not animated.
Frames are generated locally for the selected wallpaper only.
The Motion toggle and active GameMode restore or display the static artwork.

### Installer ABI errors

If an ISO build reports `libboost_python*.so ... not found`, do not create
a library symlink or bypass the linker check. Arch updated Boost after the
installer package was compiled. Update the build host and rebuild:

```bash
sudo pacman -Syu
make packages
make iso-only
```

Run the package build as a regular user with sudo access. The ISO build
now compares version-sensitive Calamares dependencies against the actual
mirror metadata before installing the image. An old installer package
must be rebuilt, not reused with incompatible libraries.
