#!/usr/bin/env python3
"""Scan episode room data for enemy class names not handled by map_class().

Proper brace-matching parser (the earlier inline heuristic scan mis-associated
template rows and over-reported classes). Usage:
    python3 tools/scan_episode_classes.py
Prints, per episode: distinct enemy-ish class names with counts + sample rooms,
flagging any name absent from the runtime map_class() list.
"""
import os
import re
import sys

SRC = "src/levels_data.c"

# names handled by map_class() in src/enemies.c - DERIVED from the
# runtime source so this tool never drifts from it (a stale hardcoded
# set mis-flagged shipped classes like Rancor/Spider/Egg as unmapped).
def _mapped_from_source():
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "..", "src", "enemies.c")).read()
    m = re.search(r'static u8 map_class\(const char \*name\)\s*\{(.*?)\n\}',
                  src, re.S)
    return set(re.findall(r'strcmp\(name,\s*"([^"]+)"\)', m.group(1)))

MAPPED = _mapped_from_source()
# non-enemy interactive/prop classes (never spawn as enemies) - handled
# by pickups.c / pads_lifts / the interactive spawn pass, not map_class
NONENEMY = {
    "FloorProp", "Cash", "RespawnPoint", "ShopTile", "EnemyCrackFake",
    "EnemyCrack", "FallingTile", "DestructableCover",
    "KeyPlace", "TreasureChest", "SecretLift", "SecretLiftFloor",
    "PressurePadActive", "PressurePadDisabled", "CratePickup",
    "FloorDecal", "FreeFloorDecal", "TopDecal",
}


def block(s, start_marker):
    i = s.index(start_marker)
    j = s.index("\n};", i)
    return s[i:j]


def top_level_items(txt):
    """Yield the text of each top-level {...} element inside txt."""
    depth = 0
    start = None
    for k, ch in enumerate(txt):
        if ch == "{":
            if depth == 0:
                start = k
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0 and start is not None:
                yield txt[start:k + 1]
                start = None


def nums(item):
    return [int(m) for m in re.findall(r"-?\d+", item)]


def main():
    s = open(SRC).read()

    nb = block(s, "class_names[] = {")
    names = re.findall(r'"([^"]+)"', nb)

    tb = block(s, "template_spawns[")
    # skip the declaration prefix AND the array opener (block() already drops
    # the closer, so including the opener would leave depth unbalanced)
    first = tb.index("{")
    tpl_classes = {}   # tpl index -> list of class names (one per spawn)
    for ti, item in enumerate(top_level_items(tb[first + 1:])):
        inner = item[item.index("{", 1):]  # after the leading n
        cls_ids = []
        for sp in top_level_items(inner[inner.index("{"):]):
            n = nums(sp)
            if n:
                cls_ids.append(names[n[0]])
        tpl_classes[ti] = cls_ids

    cb = block(s, "room_content[] = {")
    contents = []
    for item in top_level_items(cb[cb.index("{") + 1:]):
        n = nums(item)
        if len(n) >= 3:
            contents.append((n[0], n[1], n[2]))

    all_seen = {}
    for ep in range(len(re.findall(r"rooms_ep\d+\[\]", s))):
        m = re.search(rf"rooms_ep{ep}\[\]\s*=\s*\{{(.*?)\n\}};", s, re.S)
        if not m:
            continue
        cnt = {}
        rooms = {}
        for item in top_level_items(m.group(1)):
            n = nums(item)
            if len(n) < 6:
                continue
            x, y, _flags, _plan, nc, coff = n[0], n[1], n[2], n[3], n[4], n[5]
            for tpl, _xf, _yf in contents[coff:coff + nc]:
                for cn in tpl_classes.get(tpl, []):
                    cnt[cn] = cnt.get(cn, 0) + 1
                    rooms.setdefault(cn, []).append((x, y))
                    all_seen.setdefault(cn, [0, set()])
                    all_seen[cn][0] += 1
                    all_seen[cn][1].add(ep)
        un = [(cn, n, rooms[cn][:2]) for cn, n in sorted(cnt.items(),
                                                                key=lambda kv: -kv[1])
              if cn not in MAPPED and cn not in NONENEMY]
        print(f"ep{ep}: unmapped={un if un else 'none'}")

    print("\n-- all enemy-ish classes seen (count, episodes) --")
    for cn, (n, eps) in sorted(all_seen.items(), key=lambda kv: -kv[1][0]):
        if cn in NONENEMY:
            continue
        tag = "MAPPED" if cn in MAPPED else "**UNMAPPED**"
        print(f"{tag:14s} {cn:20s} {n:5d}  eps={sorted(eps)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
