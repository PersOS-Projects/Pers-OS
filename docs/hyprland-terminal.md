# Hyprland terminal

Pers Hyprland uses the packaged UWSM-managed session. Super+Q and
Super+Enter launch Alacritty through UWSM, which keeps the terminal integrated
with the systemd graphical session.

The installer creates `~/.config/alacritty/alacritty.toml` for Hyprland users.
It applies the Pers green color scheme and selects Alacritty's GLES2 renderer
for better compatibility with VMware's virtual graphics.

Konsole remains available for Plasma and other desktops. The Terminal menu
entry uses the Pers dispatcher, which selects Alacritty in Hyprland, Konsole
on Plasma, and Xfce Terminal on Xfce.
