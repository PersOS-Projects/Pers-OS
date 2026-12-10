# Hyprland shortcuts and startup

Pers OS installs `~/.config/hypr/hyprland.lua` for current Hyprland releases
and keeps `hyprland.conf` for older releases. This replaces the generated
example config that launched Kitty and used Super+M to exit.

- Super+Q or Super+Enter launches Alacritty.
- Super+B opens Firefox; Super+E opens Dolphin.
- Super+D opens Hyprlauncher; Super+K opens Pers FastKeys.
- Super+W closes the active window.
- Super+M is unbound.

The Lua startup event runs `pers-hyprpaper`, which picks a Pers wallpaper and
starts Hyprpaper for each session. The config also disables hardware cursors
to avoid VMware's duplicated mouse pointer.

Run `pers-hypr-shortcuts` from the desktop user to reinstall the Pers Hyprland
configs. It saves backups of any existing configs before replacing them.
