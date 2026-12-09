# Emojy's

Run `pers-emojys`, or launch **Emojy's** from the applications menu.
Search by English emoji name, a glyph, or aliases such as `sob`.
Click an emoji to copy it; paste into your other application with Ctrl+V.
The app stays open to keep the clipboard available on Wayland.
Ctrl+F focuses search; Enter or the Copy button copies the selected item.
Recent picks are saved locally. Skin tones and family sequences are included
as separate entries.

The embedded catalog contains 3,781 fully qualified Unicode Emoji 16.0 entries,
derived from:
https://github.com/unicode-org/unicodetools/blob/main/unicodetools/data/emoji/16.0/emoji-test.txt

See UNICODE-LICENSE.txt for the data license.

Pers OS bundles Noto Color Emoji as the picker and system emoji font. When an
iOS-style font named `Apple Color Emoji` is installed, fontconfig and Emojy's
prefer it and fall back to Noto for glyphs it does not contain. Apple Color
Emoji is Apple's artwork and is never bundled: it can only be put in an ISO you
build and keep for yourself.

To customize an ISO you build yourself, pass the font file to the build:

```
sudo PERS_EMOJI_FONT=/path/to/AppleColorEmoji.ttc bash build.sh
```

It is installed to `/usr/local/share/fonts/emoji/` in the live and installed
systems. Emoji appearance in applications with their own artwork (including
websites) is controlled by those applications. The glyphs available depend on
the installed emoji font version.

Built alongside the other Qt apps by `make packages`; `make iso` includes the
executable, launcher, font configuration and data license in the live and
installed systems.
