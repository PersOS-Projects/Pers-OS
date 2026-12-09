# Pers appearance defaults

The shared ISO contains the defaults for all five desktop choices.

- Plasma: Pers wallpaper, green accent, dark colors, bottom panel.
- Hyprland: upstream default compositor configuration and keybindings, with
  Kitty and Hyprlauncher available. Super+Q launches Kitty through a VMware
  compatibility wrapper; see hyprland-terminal.md. No Pers panel or wallpaper autostart.
- GNOME: Pers wallpaper for light/dark modes, dark preference and green
  system accent. GNOME keeps its native overview dash.
- XFCE: Pers wallpaper on detected outputs, dark GTK styling, green bottom
  panel with application menu, task list, tray and clock.
- COSMIC: Pers background defaults for both theme modes, dark mode and
  green accent in the COSMIC theme builder; native panel/dock retained.
- Konsole: Pers Green profile and color palette.

The wallpaper helper runs at first login separately for each desktop.
It records success under ~/.config/pers/appearance-v3-DESKTOP and will not
reset the wallpaper on each login. Hyprland does not run the Pers appearance helper. Existing user customization is retained after initialization.

## Cursor

Every desktop uses PersCursor, the black arrow with a white outline built from
assets/cursors into /usr/share/icons/PersCursor.

- Plasma records it in kcminputrc, XFCE in the xsettings channel
  (Gtk/CursorThemeName and Gtk/CursorThemeSize), and GTK 3 and GTK 4 apps in
  settings.ini.
- /etc/environment exports XCURSOR_THEME=PersCursor and XCURSOR_SIZE=24, which
  is what the labwc Wayland session and non-GTK toolkits read.
- The theme defines and aliases every standard Xcursor name, so no desktop
  falls back to an uninstalled theme. A missing name is what leaves an XFCE or
  labwc session with no pointer at all, since neither draws a fallback arrow.
- xf86-input-libinput is part of the ISO package list. The X server loads no
  pointer or keyboard device without an input driver, which is why an X11
  session (XFCE, Plasma X11) could start with no mouse pointer while the
  Wayland greeter still responded to it.

## Fastfetch

Run fastfetch in any terminal. Shared and new-user configs use the Pers ASCII
mark and green keys. The art is installed as
/usr/share/fastfetch/logos/pers, which is also what `fastfetch --logo pers`
looks up, so the default config and the explicit flag print the same logo.
It is plain text: fastfetch prints it without colours or image protocols.

The logo is 18 lines tall and 49 columns wide, the same height as the Arch
logo fastfetch prints, so it fits a window of that size.

The defaults are included by the next ISO build. Updating a source checkout
does not modify an already installed desktop or an existing user account.
Existing personal Fastfetch configuration takes precedence over the shared
configuration.

## Validation

Shell syntax, Fastfetch configuration against the upstream JSON schema, and
XFCE panel XML are checked during this change. Interactive desktop startup,
panel layout and COSMIC theme regeneration still require VM testing.
