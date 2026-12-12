"""Rebuild Noto's color strike while preserving its sequence shaping and metrics."""

from pathlib import Path
import subprocess
import sys
import tempfile

import uharfbuzz as hb
from fontTools.ttLib import TTFont


def glyphs(path, catalog):
    """Use actual shaping, since a skin tone or a family can span many code points."""
    font = hb.Font(hb.Face(path.read_bytes()))
    result = {}
    for line in catalog.read_text(encoding="utf-8").splitlines():
        _, text, name = line.split("\t")
        buffer = hb.Buffer()
        buffer.add_str(text)
        buffer.guess_segment_properties()
        hb.shape(font, buffer)
        items = buffer.glyph_infos
        if len(items) != 1 or not items[0].codepoint:
            raise ValueError(f"{name} does not shape to a single glyph in {path}")
        result[text] = items[0].codepoint
    if not result:
        raise ValueError("Empty emoji catalog")
    return result


def code(text):
    return "-".join(f"{ord(c):x}" for c in text if ord(c) != 0xfe0f)


def build(base, catalog, assets, renderer, output):
    font = TTFont(base, recalcTimestamp=False)
    mapping = glyphs(base, catalog)
    # A few territories share their flag glyph with another country.
    unique = {gid: text for text, gid in mapping.items()}
    files = {f.stem.replace("-fe0f", ""): f for f in sorted(assets.glob("*.webp"))}
    if not files:
        raise ValueError(f"No artwork in {assets}")
    strike, = font["CBDT"].strikeData
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        jobs = []
        for gid, text in unique.items():
            glyph = strike[font.getGlyphName(gid)]
            target = Path(tmp) / f"{gid}.png"
            key = code(text)
            # The upstream collection gives 🐱 and 😺 the same artwork.
            image = None if text == "🐱" else files.get(key)
            flip = False
            if image is None and key.endswith("-200d-27a1"):
                image = files.get(key.removesuffix("-200d-27a1"))
                flip = image is not None
            if image is None:
                # Keep the correct sequence, even for combinations missing upstream.
                target.write_bytes(glyph.imageData)
            jobs.append(f"{key}\t{image or target}\t{target}\t{int(flip)}\n")
        subprocess.run([renderer.resolve()], input="".join(jobs), text=True, check=True)
        for gid in unique:
            glyph = strike[font.getGlyphName(gid)]
            if (glyph.metrics.width, glyph.metrics.height) != (136, 128):
                raise ValueError(f"Unexpected strike size for {gid}")
            glyph.imageData = (Path(tmp) / f"{gid}.png").read_bytes()

    names = font["name"]
    # Preserve the original copyright and OFL fields. Give the derivative its own identity.
    for index in (7, 8, 9, 11, 12):
        names.removeNames(nameID=index)
    for index, value in {
        1: "Pers Color Emoji", 3: "1.000;PersOS;PersColorEmoji", 4: "Pers Color Emoji",
        5: "Version 1.000", 6: "PersColorEmoji",
        10: "Pers OS color emoji based on Noto Color Emoji, with Fluent and Pers artwork.",
    }.items():
        names.setName(value, index, 3, 1, 0x409)
    font.save(output)
    if glyphs(output, catalog) != mapping:
        raise ValueError("Emoji shaping changed in the generated font")
    print(f"Verified {len(mapping)} emoji across {len(unique)} color glyphs.")


if __name__ == "__main__":
    build(*map(Path, sys.argv[1:]))
