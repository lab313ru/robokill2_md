"""Explore every order of paying for gates in each extracted mission."""
from pathlib import Path
import re

source = (Path(__file__).resolve().parents[1] / "src/levels_data.c").read_text()
cards = {16: 0, 26: 1, 27: 2}
lift = 56


def table(name):
    body = source.split(name + "[] = {")[1].split("};")[0]
    return [list(map(int, row.split(","))) for row in re.findall(r"{([-0-9,]+)}", body)]


content = table("room_content")


def check_episode(ep):
    rooms = {}
    for x, y, flags, _, count, offset in table("rooms_ep" + str(ep)):
        # Match episode_room, which selects the first definition at each coordinate.
        templates = [t for t, _, _ in content[offset:offset + count]]
        rooms.setdefault((x, y), (flags, templates))

    start = next(r for r, (flags, _) in rooms.items() if flags & 1)
    locks = {r: i for r, (flags, _) in rooms.items()
             for i, bit in enumerate((2, 512, 1024)) if flags & bit}
    seen = set()
    pending = [frozenset()]
    while pending:
        paid = pending.pop()
        if paid in seen:
            continue
        seen.add(paid)
        front = [start]
        reached, gates = set(), set()
        keys = [0, 0, 0]
        while front:
            r = front.pop()
            if r in reached or r not in rooms:
                continue
            bypass = ep == 2 and r == (6, 2) and {(-1, 4), (1, 11)} <= paid
            if r in locks and r not in paid and not bypass:
                gates.add(r)
                continue
            reached.add(r)
            x, y = r
            front.extend([(x+1, y), (x-1, y), (x, y+1), (x, y-1)])
            for template in rooms[r][1]:
                if template in cards:
                    keys[cards[template]] += 1
                if template == lift:
                    front.extend(dest for dest, (flags, _) in rooms.items()
                                 if dest[1] == y and flags & 8192)
        for r in paid:
            keys[locks[r]] -= 1
        options = [r for r in gates if keys[locks[r]] > 0]
        assert options or len(reached) == len(rooms), (ep, paid, rooms.keys() - reached)
        pending.extend(paid | {r} for r in options)
    return len(seen)


if __name__ == "__main__":
    total = sum(check_episode(ep) for ep in range(12))
    print("All rooms reachable across", total, "unlock states in 12 episodes")
