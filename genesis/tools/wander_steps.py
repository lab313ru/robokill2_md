"""Generate exact 1/16-pixel wander steps for each campaign speed."""
from math import isqrt
from pathlib import Path

# Pick a cell up to three 16-pixel tiles away, then aim at its center.
# A transposed lookup gives the other component. Sign is applied in C.
steps = bytes(
    x * speed // max(1, isqrt(x*x + y*y))
    for speed in range(15, 22)
    for y in range(57)
    for x in range(57)
)
out = Path(__file__).resolve().parents[1] / "res" / "wander.bin"
if __name__ == "__main__":
    out.write_bytes(steps)
