# Installer interface

Pers Welcome now replaces the KDE Welcome Center on the live KDE desktop and
on the first KDE login after installation. The KDE first-run and update pages
are disabled for new users. Pers Welcome remains available in the installed
system and runs once; the live session shows it each boot.

Pers Welcome has a welcome page and a separate About Pers OS page.
The About text describes the Arch Linux package base, Calamares, Qt and
the four desktop choices currently offered in Calamares; Hyprland is temporarily unavailable in the installer. The version is taken from the build's VERSION
file through PERS_VERSION. It does not describe the distribution as a
custom kernel or restrict it to one desktop.

The welcome page carries the installation action plus the Pers OS website
(https://persos.top), the PersOS-Projects organisation and the two projects
published alongside the distribution: Afterburner for gamers and
spotify-terminal-lyrics for people who live in a terminal. Each link opens in
the default browser and nothing is contacted until the user activates it.

The launcher keeps installation controls disabled while Calamares runs.
It captures output, shows the actual exit code on failure, and exposes a
read-only details dialog. Launcher output is saved under
${XDG_STATE_HOME:-~/.local/state}/pers-installer/launcher.log.
An exit code of zero only means the installer closed: the app does not
claim installation succeeded without checking the installer's final screen.

Calamares uses matching dark surfaces, green progress/navigation colors,
readable fields and focus outlines. The desktop selector offers KDE Plasma,
COSMIC, GNOME, and XFCE; Hyprland is temporarily disabled there. Its screen
sequence and disk confirmation steps are unchanged.

## Kitty diagnostics

pers-kitty executes /usr/bin/kitty explicitly and rejects a symlink back to
itself. Kitty single-instance mode shares a renderer process instead of
starting one renderer for every invocation. It does not prevent multiple
windows or diagnose a compositor crash. The VMware graphics workaround is
retained. Startup diagnostics are copied to
${XDG_STATE_HOME:-~/.local/state}/pers-kitty/startup.log; files over 1 MiB
are rotated on the next launch.

The reported terminal failure still requires the affected VM's log to confirm
its root cause. These launcher safeguards are not a claim that the VMware
failure has been reproduced.

## Validation

Shell syntax and launcher argument routing are checked locally. YAML branding
is parsed and required slideshow assets remain configured. The updated C++
self-check is exercised by make packages on an Arch build host. Qt development
headers are unavailable in the editing environment, so C++ compilation and
visual VM tests must run on the build host.
