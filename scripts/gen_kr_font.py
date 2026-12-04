#!/usr/bin/env python3
"""Generate src/kr_font_data.h with dual Korean bitmap fonts:
- 16x16: fonts/Font/샘물고딕.fnt (344 jamo glyphs: 8*19 cho + 4*21 jung + 4*27 jong)
- 24x24: fonts/Font24/샘물.hfn (modern 191 jamo glyphs: 5*19 cho + 2*21 jung + 2*27 jong)
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_FNT16 = ROOT / "fonts" / "Font" / "샘물고딕.fnt"
DEFAULT_HFN24 = ROOT / "fonts" / "Font24" / "샘물.hfn"
OUT = ROOT / "src" / "kr_font_data.h"

MODERN_CHO_IDS = [1, 2, 12, 24, 26, 36, 70, 86, 93, 109, 118, 138, 161, 165, 171, 176, 177, 179, 185]
MODERN_JUNG_IDS = [1, 5, 6, 10, 11, 15, 16, 20, 21, 22, 23, 33, 34, 43, 46, 48, 52, 54, 64, 71, 73]
MODERN_JONG_IDS = [1, 2, 7, 12, 20, 23, 24, 36, 37, 47, 51, 58, 64, 65, 66, 70, 86, 94, 109, 118, 138, 161, 171, 176, 177, 179, 185]


def pack_glyph16(raw: bytes) -> bytes:
    xs, ys = [], []
    for y in range(16):
        row = (raw[y * 2] << 8) | raw[y * 2 + 1]
        for x in range(16):
            if row & (0x8000 >> x):
                xs.append(x)
                ys.append(y)
    if not xs:
        return bytes((0xFF, 0xFF))
    x0, x1 = min(xs), max(xs)
    y0, y1 = min(ys), max(ys)
    w, h = x1 - x0 + 1, y1 - y0 + 1
    out = bytearray([(x0 << 4) | y0, ((w - 1) << 4) | (h - 1)])
    bits = bytearray((w * h + 7) // 8)
    idx = 0
    for py in range(y0, y1 + 1):
        row = (raw[py * 2] << 8) | raw[py * 2 + 1]
        for px in range(x0, x1 + 1):
            if row & (0x8000 >> px):
                bits[idx >> 3] |= 0x80 >> (idx & 7)
            idx += 1
    out.extend(bits)
    return bytes(out)


def pack_glyph24(raw: bytes) -> bytes:
    xs, ys = [], []
    for y in range(24):
        row = (raw[y * 3] << 16) | (raw[y * 3 + 1] << 8) | raw[y * 3 + 2]
        for x in range(24):
            if row & (0x800000 >> x):
                xs.append(x)
                ys.append(y)
    if not xs:
        return bytes((0xFF, 0xFF, 0xFF))
    x0, x1 = min(xs), max(xs)
    y0, y1 = min(ys), max(ys)
    w, h = x1 - x0 + 1, y1 - y0 + 1
    hdr = x0 | (y0 << 5) | ((w - 1) << 10) | ((h - 1) << 15)
    out = bytearray([hdr & 0xFF, (hdr >> 8) & 0xFF, (hdr >> 16) & 0xFF])
    bits = bytearray((w * h + 7) // 8)
    idx = 0
    for py in range(y0, y1 + 1):
        row = (raw[py * 3] << 16) | (raw[py * 3 + 1] << 8) | raw[py * 3 + 2]
        for px in range(x0, x1 + 1):
            if row & (0x800000 >> px):
                bits[idx >> 3] |= 0x80 >> (idx & 7)
            idx += 1
    out.extend(bits)
    return bytes(out)


def build_16(path: Path):
    data = path.read_bytes()
    assert len(data) == 11520, f"Unexpected 16x16 fnt size: {len(data)}"
    kept = []
    off = 0
    for sets, slots in ((8, 20), (4, 22), (4, 28)):
        for _ in range(sets):
            for slot in range(slots):
                glyph = data[off : off + 32]
                off += 32
                if slot > 0:
                    kept.append(glyph)
    assert len(kept) == 344
    offsets = []
    blob = bytearray()
    for g in kept:
        offsets.append(len(blob))
        blob.extend(pack_glyph16(g))
    return offsets, bytes(blob)


def build_24(path: Path):
    b = path.read_bytes()
    assert b[:4] == b"\xf5\x25\xed\xd4", f"Bad HFN magic in {path}"
    assert (b[4] & 0x40) != 0, f"{path} is not 24x24 HFN"
    c1, c2, c3 = b[6], b[7], b[8]
    cho_ids = list(b[9 : 9 + c1])
    jung_ids = list(b[9 + c1 : 9 + c1 + c2])
    jong_ids = list(b[9 + c1 + c2 : 9 + c1 + c2 + c3])
    pos = 9 + c1 + c2 + c3
    n_cho, n_jung, n_jong, g_cho, g_jung, g_jong = b[pos : pos + 6]
    pos += 6
    cho_g = list(b[pos : pos + c1 + 1]); pos += c1 + 1
    jung_g = list(b[pos : pos + c2 + 1]); pos += c2 + 1
    jong_g = list(b[pos : pos + c3 + 1]); pos += c3 + 1
    nt = g_cho * g_jung * g_jong
    triples = [tuple(b[pos + 3 * i : pos + 3 * i + 3]) for i in range(nt)]
    glyph_off = pos + 3 * nt
    assert len(b) - glyph_off == (n_cho * c1 + n_jung * c2 + n_jong * c3) * 72

    # Verify single cho/jong group so 21-byte jung_group + triples suffice.
    assert all(cho_g[cho_ids.index(jid) + 1] == 0 for jid in MODERN_CHO_IDS)
    assert all(jong_g[jong_ids.index(jid) + 1] == 1 for jid in MODERN_JONG_IDS)
    assert g_cho == 1 and g_jong == 2
    modern_jung_group = [jung_g[jung_ids.index(jid) + 1] for jid in MODERN_JUNG_IDS]

    kept = []
    # Jamo-major in HFN -> bul-major in output PROGMEM
    for bul in range(n_cho):
        for jid in MODERN_CHO_IDS:
            ci = cho_ids.index(jid)
            gidx = ci * n_cho + bul
            kept.append(b[glyph_off + gidx * 72 : glyph_off + (gidx + 1) * 72])
    base_jung = n_cho * c1
    for bul in range(n_jung):
        for jid in MODERN_JUNG_IDS:
            ji = jung_ids.index(jid)
            gidx = base_jung + ji * n_jung + bul
            kept.append(b[glyph_off + gidx * 72 : glyph_off + (gidx + 1) * 72])
    base_jong = base_jung + n_jung * c2
    for bul in range(n_jong):
        for jid in MODERN_JONG_IDS:
            ki = jong_ids.index(jid)
            gidx = base_jong + ki * n_jong + bul
            kept.append(b[glyph_off + gidx * 72 : glyph_off + (gidx + 1) * 72])

    offsets = []
    blob = bytearray()
    for g in kept:
        offsets.append(len(blob))
        blob.extend(pack_glyph24(g))
    return offsets, bytes(blob), modern_jung_group, triples, (n_cho, n_jung, n_jong)


def main() -> None:
    fnt16 = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_FNT16
    hfn24 = Path(sys.argv[2]) if len(sys.argv) > 2 else DEFAULT_HFN24

    off16, blob16 = build_16(fnt16)
    off24, blob24, jung_grp, triples, (n_cho, n_jung, n_jong) = build_24(hfn24)
    total16 = len(off16) * 2 + len(blob16)
    total24 = len(off24) * 2 + len(blob24) + len(jung_grp) + len(triples) * 3

    lines = [
        "#pragma once",
        f"// Generated by scripts/gen_kr_font.py from {fnt16.name} (16x16) and {hfn24.name} (24x24).",
        f"// 16x16: {len(off16)} glyphs ({total16} B) | 24x24: {len(off24)} glyphs ({total24} B) | Total: {total16 + total24} B",
        "#include <stdint.h>",
        "#ifdef ARDUINO",
        "#include <pgmspace.h>",
        "#endif",
        "",
        f"static const uint16_t KR_GLYPH_OFF[{len(off16)}] PROGMEM = {{",
    ]
    for i in range(0, len(off16), 16):
        lines.append("  " + ", ".join(str(v) for v in off16[i : i + 16]) + ",")
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint8_t KR_GLYPH_DATA[{len(blob16)}] PROGMEM = {{")
    for i in range(0, len(blob16), 20):
        lines.append("  " + ", ".join(f"0x{b:02x}" for b in blob16[i : i + 20]) + ",")
    lines.append("};")
    lines.append("")
    lines.append(f"// 24x24 HFN composition tables (cho={n_cho} bul, jung={n_jung} bul, jong={n_jong} bul)")
    lines.append("static const uint8_t KR24_JUNG_GROUP[21] PROGMEM = {")
    lines.append("  " + ", ".join(str(v) for v in jung_grp))
    lines.append("};")
    lines.append(f"static const uint8_t KR24_TRIPLES[{len(triples)}][3] PROGMEM = {{")
    lines.append("  " + ", ".join("{" + f"{a},{b},{c}" + "}" for a, b, c in triples))
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint16_t KR24_GLYPH_OFF[{len(off24)}] PROGMEM = {{")
    for i in range(0, len(off24), 16):
        lines.append("  " + ", ".join(str(v) for v in off24[i : i + 16]) + ",")
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint8_t KR24_GLYPH_DATA[{len(blob24)}] PROGMEM = {{")
    for i in range(0, len(blob24), 20):
        lines.append("  " + ", ".join(f"0x{b:02x}" for b in blob24[i : i + 20]) + ",")
    lines.append("};")

    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Wrote {OUT} (16x16: {total16} B, 24x24: {total24} B, total: {total16 + total24} B)")


if __name__ == "__main__":
    main()
