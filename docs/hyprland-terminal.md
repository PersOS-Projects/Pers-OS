# Hyprland terminal

Hyprland uses Kitty on Super+Q, Super+Return and in the application launcher.
The installer retains Kitty, Mesa and XWayland. Konsole is retained by
the other desktop choices, but not the Hyprland choice.

## One terminal shortcut for every desktop

/usr/local/bin/pers-terminal starts the first terminal the edition keeps:
pers-kitty, then Konsole, then xfce4-terminal. It exits 127 with a message
when none is installed. The Terminal entry in the applications menu and
FastKey + Return (through Pers FastKeys) both run it, so the shortcut works
whether the machine kept Kitty or Konsole.

Xfce keeps its own xfce4-terminal, which ships the Xfce helper that
exo-open, Thunar's Open Terminal Here and the default Ctrl+Alt+T shortcut
look up. Without that helper Xfce has no default terminal and asks which
application to launch instead.

The launcher /usr/local/bin/pers-kitty detects VMware with
systemd-detect-virt. Under VMware it runs Kitty through XWayland with Mesa
software rendering, avoiding the virtual GPU rendering path. Software
rendering can be slower. This is a compatibility workaround, not a confirmed
diagnosis of every terminal crash. It does not configure Hyprland's renderer.

On physical hardware, the launcher executes Kitty normally.
The LIBGL_ALWAYS_SOFTWARE override is removed from Kitty's child shell
so applications started in the terminal keep their normal rendering settings.

For diagnosis, run pers-kitty from a terminal or TTY with access to the
graphical session and collect its error output. A VM startup test is still
needed to confirm behavior on a specific VMware host.
