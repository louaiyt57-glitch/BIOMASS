#!/usr/bin/env python3
"""Export the exact embedded BIOMASS player sprites to lossless RGBA PNG.

No image processing, palette changes, resizing, or silhouette edits are performed.
Run from the repository root: python3 tools/export_player_sprites.py
"""
from pathlib import Path
import re
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "src" / "sprites.h"
OUT = ROOT / "assets" / "characters" / "source"

def png_chunk(kind: bytes, data: bytes) -> bytes:
    body = kind + data
    return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xffffffff)

def write_png(path: Path, width: int, height: int, rgba: bytes) -> None:
    stride = width * 4
    raw = b"".join(b"\x00" + rgba[y * stride:(y + 1) * stride] for y in range(height))
    data = (b"\x89PNG\r\n\x1a\n"
            + png_chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + png_chunk(b"IDAT", zlib.compress(raw, 9))
            + png_chunk(b"IEND", b""))
    path.write_bytes(data)

def main() -> None:
    source = HEADER.read_text(encoding="utf-8")
    OUT.mkdir(parents=True, exist_ok=True)
    exported = 0
    for index in range(3):
        w = re.search(rf"SPR{index}_W\s*=\s*(\d+)", source)
        h = re.search(rf"SPR{index}_H\s*=\s*(\d+)", source)
        pixels = re.search(rf"SPR{index}\s*\[\s*\]\s*=\s*\{{(.*?)\}}\s*;", source, re.S)
        if not (w and h and pixels):
            raise SystemExit(f"Missing or malformed SPR{index} data in {HEADER}")
        width, height = int(w.group(1)), int(h.group(1))
        rgba = bytes(int(value) for value in re.findall(r"\d+", pixels.group(1)))
        expected = width * height * 4
        if len(rgba) != expected:
            raise SystemExit(f"SPR{index}: expected {expected} RGBA bytes, found {len(rgba)}")
        path = OUT / f"player_form_{index}.png"
        write_png(path, width, height, rgba)
        print(f"Exported {path.relative_to(ROOT)} ({width}x{height}, {len(rgba)} bytes)")
        exported += 1
    print(f"Done: {exported} exact source sprites exported. No layers were fabricated.")

if __name__ == "__main__":
    main()
