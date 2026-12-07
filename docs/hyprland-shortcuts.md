# Hyprland shortcuts

The installer loads /usr/share/pers/hyprland-bindings.lua after the packaged
upstream defaults. It explicitly binds the physical Q, E and Enter keys:
Super+Q and Super+Enter open Kitty through pers-kitty; Super+E opens Dolphin.
Physical keycodes keep these shortcuts usable in English and Persian layouts.
Kitty, Dolphin, XWayland and Mesa are retained for the Hyprland edition.

Existing installations with these updated files can run, as the desktop user:

    pers-hypr-shortcuts

This backs up an existing config before adding the shared bindings and reloads
the current Hyprland instance when run inside the session. It does not replace
personal configuration or change other desktop sessions.

If Windows handles Super instead of the guest, focus the VMware console and
grab input with Ctrl+G. A guest binding cannot override a shortcut intercepted
by the host. The keys must still be verified in the target VM.
