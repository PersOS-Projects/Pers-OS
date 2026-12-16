# Emojy's

Open **Emojy's** from the applications menu or run `pers-emojys`. The same
Qt 6 picker is available on KDE Plasma, GNOME, COSMIC and Xfce.
The application is hidden and disabled on Hyprland.

Search for a name, a keyword such as `sob`, or an emoji. Pasted emoji appear
before longer matches. For example, searching for ❤️ selects the red heart
before ❤️‍🔥. Click a tile or use the Copy button. Ctrl+F focuses search, Ctrl+C
copies the selected emoji and Ctrl+V pastes it in another application.
Recent picks are saved locally.

## Artwork

Local ISO builds automatically download the pinned
[AppleColorEmoji-Linux.ttf](https://github.com/samuelngs/apple-emoji-ttf/releases/download/macos-26-20260722-484daf4e/AppleColorEmoji-Linux.ttf)
from GitHub (116 MB), verify it and place it in
`/usr/share/pers/emojys/AppleColorEmoji-Linux.ttf`. Emojy's loads it directly
from the ISO or installed system without a download or user font installation.
The pinned URL, byte length and SHA-256 are in
[apple-emoji-font.h](../apps/welcome/apple-emoji-font.h). For first-launch downloads, it verifies the size and SHA-256 digest before saving
the font under `$XDG_DATA_HOME/PersOS/Emojys` (normally
`~/.local/share/PersOS/Emojys`). The grid and preview switch automatically.
Only the picker registers this font. The artwork is separate from the project's MIT
license. Public CI releases do not bundle the font by default; their first-launch
download remains available. Repository maintainers with redistribution rights can
enable bundling using the Actions variable `PERS_BUNDLE_APPLE_EMOJI=1`.

The picker uses only this exact release. Its grid and preview remain empty
until the file passes verification. If the download fails, use **Retry
download** or **Import exact font…** and select the identical release file.
Other font files are rejected, including other versions of Apple Color Emoji.

The clipboard carries the original Unicode text. Apps, websites and other
devices may display their own designs. System fonts and other desktop apps
are unchanged.

## Build and verification

Run `make packages` before `make iso-only`, or use `./built.sh` for a full
build. The picker uses the system curl executable for HTTPS downloads.

The offline ISO smoke test checks the catalog and disabled picker state
without downloading. With the verified Apple font cached, the same
`QT_QPA_PLATFORM=offscreen pers-emojys --self-test` checks all 3,781 sequences
for Apple glyphs, including layered artwork, and exact search.

## Sources and licenses

- The [Unicode Emoji 16.0 catalog](https://github.com/unicode-org/unicodetools/blob/main/unicodetools/data/emoji/16.0/emoji-test.txt)
  has 3,781 fully qualified entries. See `/usr/share/licenses/pers-emojys/UNICODE-LICENSE.txt`.
- The generated font derives from [Noto Color Emoji](https://github.com/googlefonts/noto-emoji)
  under the SIL Open Font License 1.1. See `/usr/share/licenses/pers-color-emoji/OFL.txt`.
- [Fluent Emoji](https://github.com/microsoft/fluentui-emoji) artwork is supplied
  through [LobeHub](https://github.com/lobehub/fluent-emoji). The MIT notices
  are in `/usr/share/licenses/pers-color-emoji/ARTWORK.txt`.
