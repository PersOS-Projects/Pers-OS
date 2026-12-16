# Emojy's

Open **Emojy's** from the applications menu or run `pers-emojys`. The same
Qt 6 picker ships on Plasma, Hyprland, GNOME, COSMIC and XFCE.

Search for a name, a keyword such as `sob`, or an emoji. Pasted emoji appear
before longer matches. For example, searching for ❤️ selects the red heart
before ❤️‍🔥. Click a tile or use the Copy button. Ctrl+F focuses search, Ctrl+C
copies the selected emoji and Ctrl+V pastes it in another application.
Recent picks are saved locally.

## Artwork

On first launch, Emojy's downloads the pinned
[AppleColorEmoji-Linux.ttf](https://github.com/samuelngs/apple-emoji-ttf/releases/download/macos-26-20260722-484daf4e/AppleColorEmoji-Linux.ttf)
from GitHub (116 MB). It verifies the size and SHA-256 digest before saving
the font under `$XDG_DATA_HOME/PersOS/Emojys` (normally
`~/.local/share/PersOS/Emojys`). The grid and preview switch automatically.
Only the picker registers this font. Future launches use the verified local
copy offline. The font is separate from the ISO and the project's MIT license.

During a download or when offline without a verified copy, the picker can
use Pers Color Emoji or the available system fallback. If the download
fails, use **Retry download** or **Load Apple Emoji…** to select a local file.
The font family appears above the grid.

The clipboard carries the original Unicode text. Apps, websites and other
devices may display their own designs. The portable picker also loads
`PersColorEmoji.ttf` placed beside the executable, without a system install.

## Build and verification

Run `make packages` before `make iso-only`, or use `./built.sh` for a full
build. The package recipe in `packaging/pers-color-emoji` uses the Arch
Noto Color Emoji font, a checksum-pinned archive of Fluent Emoji 3D artwork
and the Pers face renderer. This offline fallback remains available during first use.
The picker uses the system curl executable for HTTPS downloads.

The font builder shapes the full catalog before and after replacing the color
bitmaps. Each sequence must retain its glyph ID. Some territories share the
same flag design. On a built system, run the same check as the ISO boot test
with `QT_QPA_PLATFORM=offscreen pers-emojys --self-test` to verify Qt rendering
and exact search. The test never downloads fonts. With the verified Apple font
present, it checks that each sequence renders at a single position, including
layered artwork for multi-person emoji.

## Sources and licenses

- The [Unicode Emoji 16.0 catalog](https://github.com/unicode-org/unicodetools/blob/main/unicodetools/data/emoji/16.0/emoji-test.txt)
  has 3,781 fully qualified entries. See `/usr/share/licenses/pers-emojys/UNICODE-LICENSE.txt`.
- The generated font derives from [Noto Color Emoji](https://github.com/googlefonts/noto-emoji)
  under the SIL Open Font License 1.1. See `/usr/share/licenses/pers-color-emoji/OFL.txt`.
- [Fluent Emoji](https://github.com/microsoft/fluentui-emoji) artwork is supplied
  through [LobeHub](https://github.com/lobehub/fluent-emoji). The MIT notices
  are in `/usr/share/licenses/pers-color-emoji/ARTWORK.txt`.
