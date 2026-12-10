# Hyprland terminal

Hyprland uses Alacritty on Super+Q and Super+Return, and its terminal
environment variable points to Alacritty. The installer retains Alacritty,
Mesa and XWayland. Konsole remains available for Plasma and other desktops.

The installer also updates existing Hyprland configs: it moves Pers shortcuts
to the end, clears older terminal bindings, and sets the terminal variable to
Alacritty. The Terminal menu entry uses the Pers dispatcher, which selects
Alacritty in Hyprland, Konsole on Plasma and Xfce Terminal on Xfce.
