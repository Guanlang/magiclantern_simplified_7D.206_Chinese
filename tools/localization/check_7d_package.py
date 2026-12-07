#!/usr/bin/env python3
"""Check a 7D 2.0.6 package and verify glyph coverage for its Chinese catalog."""

import argparse
import functools
import operator
import struct
from pathlib import Path, PurePosixPath
from zipfile import ZipFile

from catalog import compile_catalog, load_catalog, merge_catalog


ROOT = Path(__file__).resolve().parents[2]


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def font_codes(font):
    require(len(font) >= 36 and font.startswith(b"FNT\0"), "Invalid BFNT header")
    offset, size, bitmap_size = struct.unpack_from("<III", font, 8)
    require(offset >= 36 and offset % 4 == 0 and size % 4 == 0 and
            offset + size * 2 + bitmap_size <= len(font), "Invalid BFNT table sizes")
    return set(struct.unpack_from(f"<{size // 4}I", font, offset))


def check_package(path):
    camera = ROOT / "platform/7D.206"
    included = (camera / "modules.included").read_text(encoding="utf-8").splitlines()
    expected_modules = {line for line in map(str.strip, included) if line and not line.startswith("#")}
    data = ROOT / "data/localization"
    catalog = merge_catalog(load_catalog(data / "zh_cn.json"), load_catalog(data / "7d206.json"))

    with ZipFile(path) as bundle:
        require(bundle.testzip() is None, "ZIP member CRC mismatch")
        names = bundle.namelist()
        require(len(names) == len({name.casefold() for name in names}), "Duplicate ZIP names")
        require(all(not name.lower().endswith(".fir") for name in names), "Unexpected FIR file")
        require("ML/modules/7D_206.sym" in names, "Missing 7D_206.sym")
        modules = {
            PurePosixPath(name).stem for name in names
            if name.startswith("ML/modules/") and name.endswith(".mo")
        }
        require(modules == expected_modules, "Module list mismatch")
        autoexec = bundle.read("autoexec.bin")
        require(b"Firmware : 206" in autoexec, "Expected the 2.0.6 boot image")
        require(len(autoexec) % 4 == 0 and autoexec[-8:-4] == b"\x13\xff\x2f\xe1",
                "Invalid autoexec footer")
        xor = functools.reduce(operator.xor, (word for word, in struct.iter_unpack("<I", autoexec)), 0)
        require(xor == 0, "Invalid autoexec checksum")
        require(bundle.read("ML/LANG/INDEX.TXT") == (ROOT / "data/lang/INDEX.TXT").read_bytes(),
                "Wrong language manifest")
        require(bundle.read("ML/LANG/zh_cn.lng") == compile_catalog(catalog),
                "Packed catalog differs from the translation sources")
        font = bundle.read("ML/fonts/zh_cn.bfn")
        require(font == (ROOT / "data/fonts/zh_cn.bfn").read_bytes(), "Wrong packaged font")
        available = font_codes(font)
        missing = {
            character for row in catalog["messages"] for character in row["translation"]
            if ord(character) > 127 and int.from_bytes(character.encode("utf-8"), "little") not in available
        }
        require(not missing, "Missing glyphs: " + "".join(sorted(missing)))

    print(f"7D 2.0.6: {len(modules)} modules, {len(catalog['messages'])} catalog entries, "
          f"{len(available)} font glyphs")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("zip", type=Path)
    check_package(parser.parse_args().zip)
