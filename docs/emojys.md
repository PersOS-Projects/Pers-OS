# Emojy's

Open **Emojy's** from the applications menu or run `pers-emojys`. The same
Qt 6 picker ships on Plasma, Hyprland, GNOME, COSMIC and XFCE.

Search for a name, a keyword such as `sob`, or an emoji. Pasted emoji appear
before longer matches. For example, searching for ❤️ selects the red heart
before ❤️‍🔥. Click a tile or use the Copy button. Ctrl+F focuses search, Ctrl+C
copies the selected emoji and Ctrl+V pastes it in another application.
Recent picks are saved locally.

## Artwork

The grid and preview use **Pers Color Emoji** by default. It includes glossy
faces, shaded 3D artwork across categories, and color glyphs for variants such
as different skin tones, flags and joined families. A locally installed Apple
Color Emoji font still takes priority. Noto Color Emoji remains available as
a fallback. Select **Load Apple Emoji…** and choose your local Apple Color
Emoji font to use Apple's artwork in the picker. Keep that file in place
between launches. The picker displays the selected font family above the grid.
For a private ISO, set `PERS_EMOJI_FONT` to an absolute path to the font
before running the build.

The clipboard carries the original Unicode text. Apps, websites and other
devices may display their own designs. The portable picker also loads
`PersColorEmoji.ttf` placed beside the executable, without a system install.

## Build and verification

Run `make packages` before `make iso-only`, or use `./built.sh` for a full
build. The package recipe in `packaging/pers-color-emoji` uses the Arch
Noto Color Emoji font, a checksum-pinned archive of Fluent Emoji 3D artwork
and the Pers face renderer. No network connection is needed to use the picker.

The font builder shapes the full catalog before and after replacing the color
bitmaps. Each sequence must retain its glyph ID. Some territories share the
same flag design. On a built system, run the same check as the ISO boot test
with `QT_QPA_PLATFORM=offscreen pers-emojys --self-test` to verify Qt rendering
and exact search.

## Sources and licenses

- The [Unicode Emoji 16.0 catalog](https://github.com/unicode-org/unicodetools/blob/main/unicodetools/data/emoji/16.0/emoji-test.txt)
  has 3,781 fully qualified entries. See `/usr/share/licenses/pers-emojys/UNICODE-LICENSE.txt`.
- The generated font derives from [Noto Color Emoji](https://github.com/googlefonts/noto-emoji)
  under the SIL Open Font License 1.1. See `/usr/share/licenses/pers-color-emoji/OFL.txt`.
- [Fluent Emoji](https://github.com/microsoft/fluentui-emoji) artwork is supplied
  through [LobeHub](https://github.com/lobehub/fluent-emoji). The MIT notices
  are in `/usr/share/licenses/pers-color-emoji/ARTWORK.txt`.
