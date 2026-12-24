"""Build "Bar Icons": Lucide's line icons (ISC licence) in the Nerd Font slots the bar uses, so scripts and config need no change
and a machine without this font still shows the Nerd Font icons.   build.py lucide.woff2 BarIcons.ttf"""
import ctypes, ctypes.util, sys, types
def decompress(data):                                   # fontTools wants the brotli module; the system library does the same
    lib = ctypes.CDLL(ctypes.util.find_library("brotlidec")); out = ctypes.create_string_buffer(1 << 24); n = ctypes.c_size_t(1 << 24)
    assert lib.BrotliDecoderDecompress(ctypes.c_size_t(len(data)), data, ctypes.byref(n), out) == 1
    return out.raw[:n.value]
sys.modules.setdefault("brotli", types.SimpleNamespace(decompress=decompress))
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.recordingPen import RecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.svgLib.path import parse_path
from icons import GAPS, ICONS, LOGOS
import pathlib, re
src = TTFont(sys.argv[1]); glyphs = src.getGlyphSet(); em = src["head"].unitsPerEm; low = src["hhea"].descent; high = src["hhea"].ascent
E_, MIDDLE = 1000, 365                                  # units; half the height of a capital in JetBrains Mono
order, cmap, out, widths = [".notdef"], {}, {".notdef": TTGlyphPen(None).glyph()}, {".notdef": (600, 0)}
for code, wide in GAPS.items():                            # the room between an icon and what belongs to it
    out[f"gap.{code:x}"] = TTGlyphPen(None).glyph(); order.append(f"gap.{code:x}"); cmap[code] = f"gap.{code:x}"; widths[f"gap.{code:x}"] = (wide, 0)
for code, name in ICONS.items():
    if name in LOGOS:                                   # a brand mark from simple-icons, 24 units wide, drawn downwards
        size, advance = LOGOS[name], 1400; k = size / 24; pen = TTGlyphPen(None); g = f"{name}.{code:x}"
        path = re.search(r' d="([^"]+)"', (pathlib.Path(sys.argv[1]).parent.parent / f"logos/{name}.svg").read_text()).group(1)
        parse_path(path, TransformPen(Cu2QuPen(pen, 1.0, reverse_direction=True), (k, 0, 0, -k, (advance - size) / 2, MIDDLE + size / 2)))
        out[g] = pen.glyph(); order.append(g); cmap[code] = g; widths[g] = (advance, 0); continue
    solid = name.endswith(" filled"); name = name.removesuffix(" filled")      # the outline without the hole in it
    arcs = 2 if name.endswith(" weak") else 3; name = name.split()[0]      # of the Wi-Fi sign beside a lock
    if name not in glyphs: sys.exit(f"Lucide has no icon called {name}")
    size = 1150 if name.startswith("arrow") else 1500   # of the 24-unit box, for text of 1000
    advance = 720 if name.startswith("arrow") else 1500
    k = size / em; pen = TTGlyphPen(None); g = f"{name}.{code:x}"
    shape = RecordingPen(); glyphs[name].draw(shape)
    if solid or name == "wifi-lock":
        parts, part = [], []
        for step in shape.value:
            part.append(step)
            if step[0] in ("closePath", "endPath"): parts.append(part); part = []
        wide = lambda p: max(x for _, pts in p for x, _ in filter(None, pts)) - min(x for _, pts in p for x, _ in filter(None, pts))
        if solid:
            shape.value = max(parts, key=wide)
        else:                                            # the lock: its body filled, so it is still a lock 7 pixels wide; and fewer arcs for a weaker signal
            top = lambda p: high - max(y for _, pts in p for _, y in filter(None, pts))
            left = lambda p: min(x for _, pts in p for x, _ in filter(None, pts))
            lock = [p for p in parts if left(p) > 0.48 * em]; signs = sorted((p for p in parts if left(p) <= 0.48 * em), key=top)
            if len(lock) == 3: lock.remove(min(lock, key=lambda p: (-top(p), wide(p))))
            shape.value = [step for p in signs[3 - arcs:] + lock for step in p]
    b = src["glyf"][name] if "glyf" in src else None
    centre = (low + high) / 2
    shape.replay(TransformPen(pen, (k, 0, 0, k, (advance - size) / 2, MIDDLE - centre * k)))
    out[g] = pen.glyph(); order.append(g); cmap[code] = g; widths[g] = (advance, 0)
f = FontBuilder(E_, isTTF=True); f.setupGlyphOrder(order); f.setupCharacterMap(cmap); f.setupGlyf(out)
f.setupHorizontalMetrics({g: (w, getattr(out[g], "xMin", 0) or 0) for g, (w, _) in widths.items()}); f.setupHorizontalHeader(ascent=1020, descent=-300)
f.setupNameTable({"familyName": "Bar Icons", "styleName": "Regular", "copyright": "Lucide Icons and Contributors, ISC licence"})
f.setupOS2(sTypoAscender=1020, sTypoDescender=-300, usWinAscent=1115, usWinDescent=400); f.setupPost(); f.save(sys.argv[2]); print(len(cmap), "icons")
