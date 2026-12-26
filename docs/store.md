# Store

Open **Store** from the applications menu. It is included in the live ISO and
the installed system. Store is available on KDE Plasma, COSMIC, GNOME,
Xfce, Hyprland and other desktop environments on X11 or Wayland. Its
launcher and package-management dependencies are shared across desktop
selections. Qt uses the session's display backend.

- **Discover** shows three suggested apps from your configured repositories.
  **See all** expands the list. Choose any of the six illustrated categories
  under **Browse** to filter the catalog.
- Click an app name or icon for details. **Get** starts an installation review
  and still requires confirmation and administrator approval. **Ctrl+F**
  focuses the search field on any tab.
- **Search** finds package names and descriptions. Results show the repository,
  version, installed version and any known update.
- **Installed** includes packages installed locally, even those no longer in
  the configured repositories. Search this page to find a package to remove.
- **Updates** shows pending upgrades and provides a full system update.
- **Details** shows pacman's metadata, including licenses, dependencies and
  available download sizes. Download only saves the package in the system cache.

The refresh button uses Arch's `checkupdates` from pacman-contrib with a
separate per-user catalog database, leaving the system sync database alone
during browsing. Store reads packages from the repositories and mirrors in
the system's pacman configuration. It does not use AUR or third-party installers.

Open **Settings → Mirrors** in Store to edit the system mirror order, enable or
disable servers with comments, or move the Arch geo mirror to the top. Save
requires administrator approval and validates the standard HTTP(S) Server
lines. Store backs up the old list to `/etc/pacman.d/mirrorlist.pers-store-backup`
and offers **Restore previous**. Changing mirrors does not disable package
signature verification or change repository definitions. Store refreshes its
isolated catalog using the new list; normal package operations still follow
pacman's full-upgrade rules.

Installation uses a synchronized pacman system upgrade with the selected
package. Removal keeps pacman's dependency checks. Download only uses the
current system database, so stale entries may require a system update first.
Transactions need administrator approval and preserve package signature checks
and interactive confirmations. The dialog shows the actual pacman output and
accepts Yes, No or numbered responses as requested by pacman. If a
session has no PolicyKit authentication agent, Store starts the installed
graphical agent as the current user and retries authentication once.
Authorization is still required.

Mirror settings are system-wide; cached catalog data is per user. Changes in a live session are
temporary unless the live environment has persistent storage.

## NVIDIA drivers

Store automatically detects NVIDIA display devices from PCI sysfs at launch.
Open the NVIDIA notice or **Settings → NVIDIA drivers** to see detected GPUs,
their current kernel driver and the recommended packages. Compatibility is
checked against NVIDIA's 620.85.02 open module hardware table, including
subsystem IDs where required. Unknown and older GPUs are not automatically
installed. The detector selects the official open driver for the installed
Arch kernel(s), with matching headers for DKMS when needed, and includes
32-bit NVIDIA libraries if multilib is enabled. No AUR or standalone .run
installer is used. Installation is explicitly approved via PolicyKit and
pacman, with signatures and the full system upgrade workflow intact.
Reboot after installation. Automatic installation is disabled in the live
ISO, with unrecognized kernels, and when Secure Boot is detected.
