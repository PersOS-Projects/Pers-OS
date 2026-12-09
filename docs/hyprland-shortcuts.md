# Hyprland shortcuts

Hyprland reads hyprland.conf, not a Lua file. The installer copies
/usr/share/pers/hyprland.conf to ~/.config/hypr/hyprland.conf when the desktop
user has no config yet; that file ends with a source line for
/usr/share/pers/hyprland-bindings.conf, which holds the Pers keys:

- Super+Return and Super+Q open Kitty through pers-kitty.
- Super+E opens Dolphin, Super+B Firefox, Super+K the shortcut list,
  Super+D the hyprlauncher application launcher.
- Alt+Return and Alt+Q open Kitty too, for hosts that keep the Windows key.

The app keys are sourced last, so they replace the upstream defaults bound to
the same keys. Physical key positions keep them usable in English and Persian
layouts. Kitty, Dolphin, XWayland and Mesa are retained for the Hyprland
edition.

Existing installations with these updated files can run, as the desktop user:

    pers-hypr-shortcuts

This installs the Pers config when there is none, otherwise it backs up the
existing file, removes the old dofile line for the Lua file that Hyprland never
read, appends the source line and reloads the running session.

If Windows handles Super instead of the guest, focus the VMware console and
grab input with Ctrl+G, or use the Alt fallbacks. A guest binding cannot
override a shortcut intercepted by the host. The keys must still be verified in
the target VM.
