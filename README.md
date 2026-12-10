# Pers Linux 0.2.0

![Pers Linux logo](assets/logo.png)

An independent Arch Linux-based desktop distribution with a KDE Plasma live session, green mountain artwork, and an English welcome screen built with C++17 and Qt 6. It uses real Linux packages, not a simulated desktop or custom kernel. Calamares provides graphical disk installation; Pers owns its branding, welcome app, live-session configuration, and build tooling.

## Live session

- Username: `perslinux`
- Password: `perslinux` (live media only; no root login or SSH server enabled).
- KDE Plasma Wayland, Breeze Dark, Persian and English locales, Firefox, Dolphin, Konsole, Kate, GCC/G++, Git and Fastfetch.
- **Wallpapers:** right-click the KDE Plasma desktop and open **Desktop and Wallpaper** to browse eight additional green wallpapers. Pers Linux Mountains is the default.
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

It installs the prerequisites, compiles the native apps and the Calamares package as your own user, runs mkarchiso, and prints the ISO path with its SHA-256. It asks for your password once when you are not root; run it as root (`su -c './built.sh'`) on a machine where sudo is not set up.

The individual steps are still available:

```bash
make check
make packages   # unprivileged source build + C++ welcome and shortcut tests
make iso        # builds packages as your user, then asks sudo for the Archiso step only
```

Running `./build.sh` as root works too: it installs the missing build dependencies and compiles the packages as the repository's owner (makepkg never runs as root), then runs mkarchiso.

The Calamares recipe downloads a pinned upstream release with SHA-256 verification. Dependencies are obtained from Arch's signed official repositories. The ISO generator stages the installed Archiso releng profile in a fresh directory, preserving BIOS and UEFI support, and adds Pers packages and assets. ISO and SHA256SUMS appear in `out/`.

## Package trust and signing

Arch packages retain their original signatures and official Arch keyring. Pers's locally built Calamares package and repository database are signed with a separate Pers key, with required signatures enforced on the local repository. The public key and fingerprint ship with the ISO; no private key is put in the ISO, GitHub repository or artifact.

Automatic CI builds currently generate a fresh, disposable **Pers OS Build Signing** key for each build. This authenticates the local package during that build, but is not a permanent distribution signing identity. To use a persistent maintainer identity, create and protect your own key locally (with a passphrase), obtain its fingerprint, and run:

```bash
gpg --quick-generate-key "Pers OS Package Signing" ed25519 sign 2y
gpg --list-secret-keys --with-fingerprint "Pers OS Package Signing"
PERS_SIGNING_FPR=YOUR_FULL_FINGERPRINT make packages
```

Keep the private key backed up securely outside the source tree. Only add the proposed email `admin@persos.top` to a permanent key once you control the domain and address. The uploaded public key is named `pers-build.gpg` and its fingerprint is in `PERS_SIGNING_FINGERPRINT`.

To run the no-disk QEMU live smoke check, install `qemu-desktop` and run:

```bash
make boot-test ISO=out/pers-linux-0.2.0-x86_64.iso
# UEFI: set OVMF_CODE and OVMF_VARS for your host if the standard paths differ.
make boot-test ISO=out/pers-linux-0.2.0-x86_64.iso BOOT_MODE=uefi
```

## CI and ISO downloads

Every push to main builds the C++ app and Calamares, creates an ISO, checks its checksum, and boots it in both BIOS and UEFI QEMU with no virtual disk attached. The smoke checks detect the actual Plasma session, test the English welcome app, and verify that the Firefox and Konsole launchers are available. Only builds that pass the live boot checks are published. Actions artifact storage is 500 MB on a free private repository and a single release asset must be under 2 GiB, while the ISO is about 2.9 GB: the workflow therefore uploads nothing to Actions artifacts and publishes the ISO on one rolling release instead, split into parts of 1900 MiB each. Release assets do not count against the artifact quota. The workflow needs `contents: write` for the release only.

Download from the `iso-latest` release, verify the parts, concatenate them, and verify the ISO:

```sh
sha256sum --check PARTS_SHA256SUMS
cat pers-linux-*.iso.part-* > pers-linux.iso
sha256sum --check SHA256SUMS
```

The release also carries `SHA256SUMS`, `SOURCE_COMMIT`, the Pers signing key and fingerprint, and `boot-logs.zip` with both QEMU serial logs. The run summary links to it.

- [Builds and logs](https://github.com/PersOS-Projects/Pers-OS/actions)
- [Latest ISO build](https://github.com/PersOS-Projects/Pers-OS/releases/tag/iso-latest)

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
