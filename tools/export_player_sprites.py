#!/usr/bin/env python3
"""Export exact embedded BIOMASS RGBA sprites to lossless PNG.

Run from the repository root: python3 tools/export_player_sprites.py
No resizing, palette changes, segmentation guesses, or silhouette edits occur.
"""
from pathlib import Path
import re
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1]
HEADERS = (
    (ROOT / "src" / "sprites.h", "SPR", 3, "player"),
    (ROOT / "src" / "sprites_enemies.h", "ESPR", 10, "enemy"),
)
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
    OUT.mkdir(parents=True, exist_ok=True)
    exported = 0
    for header, prefix, count, group in HEADERS:
        source = header.read_text(encoding="utf-8")
        for index in range(count):
            w = re.search(rf"{prefix}{index}_W\s*=\s*(\d+)", source)
            h = re.search(rf"{prefix}{index}_H\s*=\s*(\d+)", source)
            pixels = re.search(rf"{prefix}{index}\s*\[\s*\]\s*=\s*\{{(.*?)\}}\s*;", source, re.S)
            if not (w and h and pixels):
                raise SystemExit(f"Missing or malformed {prefix}{index} data in {header}")
            width, height = int(w.group(1)), int(h.group(1))
            rgba = bytes(int(value) for value in re.findall(r"\d+", pixels.group(1)))
            expected = width * height * 4
            if len(rgba) != expected:
                raise SystemExit(f"{prefix}{index}: expected {expected} RGBA bytes, found {len(rgba)}")
            path = OUT / f"{group}_{index:02d}.png"
            write_png(path, width, height, rgba)
            print(f"Exported {path.relative_to(ROOT)} ({width}x{height}, {len(rgba)} bytes)")
            exported += 1
    print(f"Done: {exported} exact source sprites exported. No layers were fabricated.")


if __name__ == "__main__":
    main()
