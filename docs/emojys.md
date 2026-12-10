# Emojy's

Launch **Emojy's** from the applications menu or run `pers-emojys`.
It is a Qt 6 application included on every Pers OS desktop edition
(Plasma, Hyprland, GNOME, COSMIC and XFCE), with one desktop-neutral launcher.

Search by English emoji name, a glyph, or aliases such as `sob`. Browse
categories or recent picks. Click an emoji to copy it; paste into another
application with Ctrl+V. The app stays open so the clipboard remains available
on both Wayland and X11. Ctrl+F focuses search; Ctrl+C or the Copy button copies
the selected emoji. Recent picks are saved locally.

The selector uses a compact, rounded dark-green layout with a large preview.
It prefers Apple Color Emoji only when it is already installed on the system;
otherwise it uses the bundled Noto Color Emoji font. The Apple font and artwork
are proprietary, so Pers OS does not bundle them. People building a private ISO
can optionally provide their own font through `PERS_EMOJI_FONT` as described
in `build.sh`. Emoji appearance inside websites and apps with their own artwork
is controlled by those apps.

The embedded catalog contains 3,781 fully qualified Unicode Emoji 16.0 entries,
derived from:
https://github.com/unicode-org/unicodetools/blob/main/unicodetools/data/emoji/16.0/emoji-test.txt

See `/usr/share/licenses/pers-emojys/UNICODE-LICENSE.txt` for the data license.

The executable, desktop launcher, Noto font and emoji catalog are included in
the live and installed systems, regardless of desktop choice.
