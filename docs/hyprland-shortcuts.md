# Hyprland startup and shortcuts

Pers OS selects the packaged `hyprland-uwsm.desktop` session. UWSM starts
Hyprland with the systemd session environment used by current Arch systems.
The installer retains UWSM whenever Hyprland is selected, regardless of the
chosen login manager.

- Super+Q or Super+Enter launches Alacritty.
- Super+B opens Firefox; Super+E opens Dolphin.
- Super+D opens Hyprlauncher; Super+K opens Pers FastKeys.
- Super+W closes the active window.
- Super+M remains unbound.

The Lua startup event starts Pers's random wallpaper helper. The config
disables hardware cursors to avoid VMware's duplicated mouse pointer.
UWSM environment settings are installed in `~/.config/uwsm/env`.

Run `pers-hypr-shortcuts` from the desktop user to reinstall the Pers
Hyprland, Alacritty, and UWSM configuration. Existing files are backed up
before replacement.
