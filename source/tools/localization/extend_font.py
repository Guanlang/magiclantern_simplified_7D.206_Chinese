#!/usr/bin/env python3
"""Add the glyphs used by the catalogs to the bundled BFNT."""

import argparse
import struct
from pathlib import Path

from catalog import load_catalog, merge_catalog


def glyph_record(font, character):
    from PIL import Image, ImageDraw

    size = 32
    canvas = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(canvas)
    x = round((size - font.getlength(character)) / 2)
    draw.text((x, -2), character, font=font, fill=255)
    pixels = canvas.load()
    bitmap = bytearray()
    for y in range(size):
        for first_x in range(0, size, 8):
            packed = 0
            for x in range(first_x, first_x + 8):
                packed = (packed << 1) | (pixels[x, y] >= 80)
            bitmap.append(packed)
    if not any(bitmap):
        raise ValueError(f"empty glyph for {character!r}")
    return struct.pack("<5H", size, size, size, 0, 0) + bitmap


def extend_font(bfnt, catalog, source):
    from PIL import ImageFont

    if bfnt[:4] != b"FNT\0":
        raise ValueError("expected an existing BFNT font")
    offset, table_size, bitmap_size = struct.unpack_from("<III", bfnt, 8)
    if table_size % 4 or offset + 2 * table_size + bitmap_size > len(bfnt):
        raise ValueError("invalid BFNT table sizes")
    count = table_size // 4
    codes = struct.unpack_from(f"<{count}I", bfnt, offset)
    locations = struct.unpack_from(f"<{count}I", bfnt, offset + table_size)
    bitmap_start = offset + table_size * 2
    ends = (*locations[1:], bitmap_size)
    glyphs = {
        code: bfnt[bitmap_start + start:bitmap_start + end]
        for code, start, end in zip(codes, locations, ends)
    }
    required = {
        character for row in catalog["messages"] for character in row["translation"]
        if ord(character) > 127
    }
    missing = sorted(
        character for character in required
        if int.from_bytes(character.encode("utf-8"), "little") not in glyphs
    )
    if not missing:
        return bfnt, missing

    font = ImageFont.truetype(str(source), 30)
    notdef = glyph_record(font, "\U0010FFFF")
    for character in missing:
        glyph = glyph_record(font, character)
        if glyph == notdef:
            raise ValueError(f"source font does not contain {character!r}")
        glyphs[int.from_bytes(character.encode("utf-8"), "little")] = glyph

    sorted_codes = sorted(glyphs)
    new_locations = []
    bitmap = bytearray()
    for code in sorted_codes:
        new_locations.append(len(bitmap))
        bitmap.extend(glyphs[code])
    header = bytearray(bfnt[:offset])
    struct.pack_into("<II", header, 12, len(sorted_codes) * 4, len(bitmap))
    code_table = struct.pack(f"<{len(sorted_codes)}I", *sorted_codes)
    offset_table = struct.pack(f"<{len(new_locations)}I", *new_locations)
    return bytes(header + code_table + offset_table + bitmap), missing


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bfnt", type=Path)
    parser.add_argument("catalog", type=Path)
    parser.add_argument("--overlay", type=Path)
    parser.add_argument("--source-font", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    catalog = load_catalog(args.catalog)
    if args.overlay:
        catalog = merge_catalog(catalog, load_catalog(args.overlay))
    result, missing = extend_font(args.bfnt.read_bytes(), catalog, args.source_font)
    args.output.write_bytes(result)
    print(f"Added {len(missing)} glyphs: {''.join(missing)}")


if __name__ == "__main__":
    main()
