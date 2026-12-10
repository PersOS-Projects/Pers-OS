# Hyprland terminal

Hyprland's Lua config sets Alacritty as the terminal on Super+Q and
Super+Enter. The config is installed at `~/.config/hypr/hyprland.lua`, which
is the path used by current Hyprland releases. Pers OS also installs the
older `hyprland.conf` for compatibility with older package versions.

The installer creates `~/.config/alacritty/alacritty.toml` for Hyprland users.
It applies the Pers green color scheme and selects Alacritty's GLES2 renderer
for better compatibility with VMware's virtual graphics.

Konsole remains available for Plasma and other desktops. The Terminal menu
entry uses the Pers dispatcher, which selects Alacritty in Hyprland, Konsole
on Plasma, and Xfce Terminal on Xfce.
