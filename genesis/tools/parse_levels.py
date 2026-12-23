#!/usr/bin/env python3
"""Extract RoboKill 2 level data from the decompiled AS3 into C arrays.

Flat-chunk parsing (no bracket balancing): each room cell literal is the text
between two `if(param2 ==` markers, each template body is the text between
`var _loc3_:Array =` and the following `for each`.  Entries are flat
`[Kind,a,b,...]` groups, so a plain regex per chunk is reliable even with the
decompiler's mid-literal line wraps.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "analysis/script/scripts/Levels"
OUT_C = sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / "src/levels_data.c"

GRID_W, GRID_H = 15, 11
PIT = 255
RAIL = 254
# GameLevel.getFloor keeps these FloorDecal frames for mergeRails().
# FreeFloorDecal uses some of the same images without collision.
RAIL_FRAMES = {11, 12, 26, 27, 28, 29, 56, 57, 59, 60, 61, 62, 73, 79, 81, 84, 85}
MAX_SPAWNS = 12


def read(p):
    with open(p) as f:
        return f.read()


def parse_main_levels():
    src = read(f"{SRC}/mainGameLevels.as")
    episodes = {}
    for ep in range(12):
        m = re.search(rf"if\(param1 == {ep}\)\s*\{{", src)
        if not m:
            continue
        nxt = re.search(r"if\(param1 == \d+\)", src[m.end():])
        block = src[m.end(): m.end() + nxt.start()] if nxt else src[m.end():]
        # split into cell chunks at each `if(param2 ==`
        marks = [mm.start() for mm in re.finditer(r"if\(param2 == (-?\d+) && param3 == (-?\d+)\)", block)]
        rooms = []
        for i, mk in enumerate(marks):
            cm = re.match(r"if\(param2 == (-?\d+) && param3 == (-?\d+)\)", block[mk:])
            chunk = block[mk: marks[i + 1] if i + 1 < len(marks) else len(block)]
            cells = []
            for em in re.finditer(
                    r"new\s+(decalSet|defaultSet|propertiesSet)\(\)\s*,\s*(\d+)\s*,\s*([\d.]+)\s*,\s*([\d.]+)", chunk):
                cells.append((em.group(1), int(em.group(2)), float(em.group(3)), float(em.group(4))))
            rooms.append((int(cm.group(1)), int(cm.group(2)), cells))
        episodes[ep] = rooms
    return episodes


def parse_decal_set():
    src = read(f"{SRC}/decalSet.as")
    plans = {}
    marks = [(int(mm.group(1)), mm.start()) for mm in re.finditer(r"internal function createLevel(\d+)\(", src)]
    for i, (n, at) in enumerate(marks):
        end = marks[i + 1][1] if i + 1 < len(marks) else len(src)
        body = src[at:end]
        am = re.search(r"var _loc3_:Array = ", body)
        if not am:
            continue
        region = body[am.end(): body.index("for each", am.end())]
        grid = [[PIT] * GRID_W for _ in range(GRID_H)]
        decals = []
        for em in re.finditer(r"\[\s*(FloorTile|LargeFloorTile|FloorDecal|FreeFloorDecal|TopDecal)\s*,([^\]]*)\]", region):
            kind = em.group(1)
            nums = [float(x) for x in re.findall(r"-?[\d.]+", em.group(2))]
            if kind in ("FloorTile", "LargeFloorTile"):
                x, y, t = int(nums[0]), int(nums[1]), int(nums[2])
                gi, gj = (x - 36) // 52, (y - 40) // 52
                if 0 <= gi < GRID_W and 0 <= gj < GRID_H:
                    # GameLevel.getFloor uses bitmap dimensions. Zero-based
                    # frames 23 and 26 are centered 156px plates (images 24/27).
                    span = 2 if kind == "LargeFloorTile" else 3 if t in (23, 26) else 1
                    if span == 3:
                        gi -= 1
                        gj -= 1
                    for di in range(span):
                        for dj in range(span):
                            if 0 <= gi + di < GRID_W and 0 <= gj + dj < GRID_H:
                                grid[gj + dj][gi + di] = t
            else:
                decals.append((kind, nums))
        for kind, data in decals:
            if kind == "FloorDecal" and len(data) >= 3 and data[2] in RAIL_FRAMES:
                col, row = (int(data[0])-10)//52, (int(data[1])-14)//52
                if 0 <= col < GRID_W and 0 <= row < GRID_H:
                    grid[row][col] = RAIL
        plans[n] = (grid, decals)
    return plans


def parse_default_set():
    src = read(f"{SRC}/defaultSet.as")
    tpls = {}
    marks = [(int(mm.group(1)), mm.start()) for mm in re.finditer(r"internal function createLevel(\d+)\(", src)]
    for i, (n, at) in enumerate(marks):
        end = marks[i + 1][1] if i + 1 < len(marks) else len(src)
        body = src[at:end]
        am = re.search(r"var _loc3_:Array = ", body)
        if not am:
            continue
        region = body[am.end(): body.index("for each", am.end())]
        spawns = []
        for em in re.finditer(r"\[([A-Za-z_][A-Za-z0-9_]*),\s*([\d.]+),\s*([\d.]+)(?:,\s*([^\]]*))?\]", region):
            spawns.append((em.group(1), float(em.group(2)), float(em.group(3)), (em.group(4) or "").strip()))
        tpls[n] = spawns
    return tpls


def q(f):
    return int(round(f * 255))


def main():
    eps = parse_main_levels()
    plans = parse_decal_set()
    tpls = parse_default_set()
    classes = sorted({c for t in tpls.values() for c, _, _, _ in t})
    cid = {c: i for i, c in enumerate(classes)}
    n_plans = max(plans) + 1 if plans else 0
    max_tpl = max(tpls) if tpls else 0

    L = []
    L.append("/* Generated by tools/parse_levels.py - do not edit. */")
    L.append('#include "levels_data.h"')
    L.append("")
    L.append("const char *const class_names[] = {")
    for c in classes:
        L.append(f'    "{c}",')
    L.append("};")
    L.append("")
    L.append(f"const u8 floor_plans[{n_plans}][{GRID_W * GRID_H}] = {{")
    for n in range(n_plans):
        grid = (plans.get(n) or ([[PIT] * GRID_W for _ in range(GRID_H)], []))[0]
        flat = [v for row in grid for v in row]
        L.append("    {" + ",".join(str(v) for v in flat) + "},")
    L.append("};")
    L.append("")
    L.append(f"const RmSpawn template_spawns[{max_tpl + 1}] = {{")
    for n in range(max_tpl + 1):
        sp = tpls.get(n, [])[:MAX_SPAWNS]
        body = ",".join(f"{{{cid[c]},{int(x)},{int(y)}}}" for c, x, y, _ in sp) or "{0,0,0}"
        L.append(f"    {{{len(sp)}, {{{body}}}}},")
    L.append("};")
    L.append("")

    room_meta = []
    for ep in range(12):
        for x, y, cells in eps.get(ep, []):
            content = [(s, xf, yf) for k, s, xf, yf in cells if k == "defaultSet"]
            room_meta.append((ep, x, y, cells, len(content)))

    L.append("const RmContent room_content[] = {")
    for ep, x, y, cells, nc in room_meta:
        body = ",".join(f"{{{s},{q(xf)},{q(yf)}}}" for s, xf, yf in
                        [(s, xf, yf) for k, s, xf, yf in cells if k == "defaultSet"]) or "{0,0,0}"
        L.append("    " + body + ",")
    L.append("};")
    L.append("")

    off = 0
    per_ep = {ep: [] for ep in range(12)}
    for ep, x, y, cells, nc in room_meta:
        flags = 0
        plan = 0
        for k, s, xf, yf in cells:
            if k == "propertiesSet":
                flags |= 1 << s
            elif k == "decalSet":
                plan = s
        per_ep[ep].append((x, y, flags, plan, nc, off))
        off += max(nc, 1)

    L.append("const RoomDef rooms_empty[] = {{0,0,0,0,0,0}};")
    for ep in range(12):
        L.append(f"const RoomDef rooms_ep{ep}[] = {{")
        for x, y, flags, plan, nc, coff in per_ep[ep]:
            L.append(f"    {{{x},{y},{flags},{plan},{nc},{coff}}},")
        L.append("};")
    L.append("")
    L.append("const EpisodeDef episodes[12] = {")
    for ep in range(12):
        arr = f"rooms_ep{ep}" if per_ep[ep] else "rooms_empty"
        L.append(f"    {{{len(per_ep[ep])}, {arr}}},")
    L.append("};")
    with open(OUT_C, "w") as f:
        f.write("\n".join(L) + "\n")
    print(f"wrote {OUT_C}: {sum(len(v) for v in eps.values())} rooms, "
          f"{n_plans} plans, {len(tpls)} templates, {len(classes)} classes, {off} content slots")


if __name__ == "__main__":
    main()