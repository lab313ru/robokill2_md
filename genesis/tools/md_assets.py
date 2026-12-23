#!/usr/bin/env python3
"""Asset pipeline for the RoboKill 2 Genesis port.

Converts the extracted Flash PNG frames into Genesis-friendly resources:

  * Genesis CRAM colors are 4 bits per channel (RGB444); index 0 is the
    transparent color for rescomp indexed images.
  * `quantize`  : one image  -> 16-color indexed PNG (RGB444, index0=transparent)
  * `sheet`     : N frames   -> one sprite-sheet PNG (grid, rows = animations)

Usage:
  md_assets.py quantize  IN.png OUT.png [--colors 15]
  md_assets.py sheet     OUT.png --cols C [--frame-w W --frame-h H] FRAMES...
  md_assets.py composite OUT.png --below base.png --above a.png b.png ...
"""
import sys
import argparse
from PIL import Image


def to_444(rgb):
    """Round an 8-bit RGB tuple to Genesis RGB444."""
    return tuple((c >> 4) << 4 for c in rgb)


BAYER4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def load_palette(path):
    """Read a #RRGGBB palette file (first entry = transparent slot)."""
    pal = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if line.startswith("#") and len(line) == 7:
                pal.append((int(line[1:3], 16), int(line[3:5], 16), int(line[5:7], 16)))
    return pal


def quantize_fixed(img, pal, alpha_thresh=128, dither=False):
    """Map opaque pixels to the nearest entry of a fixed 16-color palette."""
    img = img.convert("RGBA")
    alpha = img.getchannel("A")
    rgb = img.load()
    w, h = img.size
    out = Image.new("P", (w, h))
    opal = []
    for c in pal:
        opal.extend((c[0], c[1], c[2]))
    out.putpalette(opal[: 16 * 3])
    o = out.load()
    for y in range(h):
        for x in range(w):
            r, g, b, a = rgb[x, y]
            if a < alpha_thresh:
                o[x, y] = 0
                continue
            r, g, b = (r >> 4) << 4, (g >> 4) << 4, (b >> 4) << 4
            if dither:
                t = (BAYER4[y % 4][x % 4] / 16.0 - 0.5) * 24
                r, g, b = max(0, min(240, r + t)), max(0, min(240, g + t)), max(0, min(240, b + t))
            best = 1
            bd = 1 << 30
            for i in range(1, len(pal)):
                c = pal[i]
                d = (r - c[0]) ** 2 + (g - c[1]) ** 2 + (b - c[2]) ** 2
                if d < bd:
                    bd = d
                    best = i
            o[x, y] = best
    return out


def quantize_genesis(img, max_colors=15, alpha_thresh=128, palette=None, dither=False):
    """Return an indexed image using a shared Genesis palette.

    Index 0 is left fully transparent for rescomp.  With `palette` (list of
    16 RGB tuples) pixels are snapped to that fixed palette (Genesis shows 4
    palettes x 16 colors at once, so sprites must share one).  Otherwise a
    median-cut palette is derived from the image itself.
    """
    if palette is not None:
        return quantize_fixed(img, palette, alpha_thresh, dither)
    img = img.convert("RGBA")
    alpha = img.getchannel("A")
    rgb = img.convert("RGB")

    mask = [1 if a >= alpha_thresh else 0 for a in alpha.getdata()]
    w, h = img.size

    # Dominant opaque color = fill for masked-out pixels so the median cut
    # is not dominated by glow/shadow gradients.
    counts = {}
    data = rgb.load()
    for i, m in enumerate(mask):
        if m:
            c = data[i % w, i // w]
            counts[c] = counts.get(c, 0) + 1
    dominant = max(counts, key=counts.get) if counts else (128, 128, 128)

    flat = list(rgb.getdata())
    biased = [dominant if not mask[i] else flat[i] for i in range(len(flat))]
    src = Image.new("RGB", (w, h))
    src.putdata(biased)

    n_colors = max_colors
    q = src.quantize(colors=n_colors, method=Image.MEDIANCUT, kmeans=1)
    pal = q.getpalette()[: n_colors * 3]

    # Round to RGB444 and drop duplicates / keep slot 0 free for transparency.
    rounded = []
    for i in range(n_colors):
        c = to_444(pal[i * 3 : i * 3 + 3])
        if c not in rounded:
            rounded.append(c)

    # Build final palette: index 0 = transparent marker color.
    final = [(0, 0, 0)] + rounded[: max_colors - 1]
    # Pad to 16 entries if we came up short.
    while len(final) < 16:
        cand = ((len(final) * 37) % 240, (len(final) * 91) % 240, (len(final) * 53) % 240)
        cand = to_444(cand)
        if cand not in final:
            final.append(cand)

    # Map each quantized color to its nearest final color.
    lut = {}
    for i in range(n_colors):
        c = to_444(pal[i * 3 : i * 3 + 3])
        best = min(range(1, len(final)), key=lambda j: dist2(c, final[j]))
        lut[i] = best

    idx = q.load()
    out = Image.new("P", (w, h))
    opal = []
    for j, c in enumerate(final):
        opal.extend((c[0], c[1], c[2]))
    out.putpalette(opal[: 16 * 3])
    o = out.load()
    for i in range(w * h):
        o[i % w, i // w] = 0 if not mask[i] else lut[idx[i % w, i // w]]
    return out


def dist2(a, b):
    return (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2


def compose_sheet(paths, cols, frame_w=None, frame_h=None):
    """Lay frames out in a grid; returns (Image, frame_w, frame_h)."""
    imgs = [Image.open(p).convert("RGBA") for p in paths]
    fw = frame_w or max(i.width for i in imgs)
    fh = frame_h or max(i.height for i in imgs)
    # rescomp requires tile-aligned (multiple of 8) sheet dimensions.
    fw = (fw + 7) // 8 * 8
    fh = (fh + 7) // 8 * 8
    rows = (len(imgs) + cols - 1) // cols
    sheet = Image.new("RGBA", (cols * fw, rows * fh), (0, 0, 0, 0))
    for n, im in enumerate(imgs):
        r, c = divmod(n, cols)
        ox = c * fw + (fw - im.width) // 2
        oy = r * fh + (fh - im.height) // 2
        sheet.paste(im, (ox, oy), im)
    return sheet, fw, fh


def composite_layers(paths):
    """Alpha-composite layers bottom-to-top (first = bottom)."""
    base = Image.open(paths[0]).convert("RGBA")
    for p in paths[1:]:
        base.alpha_composite(Image.open(p).convert("RGBA"))
    return base


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)

    q = sub.add_parser("quantize")
    q.add_argument("inp")
    q.add_argument("out")
    q.add_argument("--colors", type=int, default=15)
    q.add_argument("--palette")
    q.add_argument("--dither", action="store_true")

    s = sub.add_parser("sheet")
    s.add_argument("out")
    s.add_argument("--cols", type=int, default=8)
    s.add_argument("--frame-w", type=int)
    s.add_argument("--frame-h", type=int)
    s.add_argument("--palette")
    s.add_argument("--dither", action="store_true")
    s.add_argument("frames", nargs="+")

    c = sub.add_parser("composite")
    c.add_argument("out")
    c.add_argument("--below", required=True)
    c.add_argument("--above", nargs="*")

    a = ap.parse_args()

    if a.cmd == "quantize":
        img = Image.open(a.inp)
        pal = load_palette(a.palette) if a.palette else None
        out = quantize_genesis(img, a.colors, palette=pal, dither=a.dither)
        out.save(a.out)
        print(f"{a.out}: {out.size}")
    elif a.cmd == "sheet":
        sheet, fw, fh = compose_sheet(a.frames, a.cols, a.frame_w, a.frame_h)
        pal = load_palette(a.palette) if a.palette else None
        qimg = quantize_genesis(sheet, palette=pal, dither=a.dither)
        qimg.save(a.out)
        print(f"{a.out}: {qimg.size} frame={fw}x{fh}")
    elif a.cmd == "composite":
        paths = [a.below] + (a.above or [])
        img = composite_layers(paths)
        qimg = quantize_genesis(img)
        qimg.save(a.out)
        print(f"{a.out}: {qimg.size}")


if __name__ == "__main__":
    main()