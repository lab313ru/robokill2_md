"""Rebuild converted assets in a scratch directory, then copy final outputs."""
import argparse
from pathlib import Path
import re
from shutil import copyfile
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
STAGES = {
    "levels": ["parse_levels", "door_landings", "weapon_stats"],
    "graphics": ["make_real_art", "presentation", "interface_art", "menu_art",
                 "actor_art", "actor_parts", "actor_directions", "make_bulletart"],
    "audio": ["soundtrack"],
}


def unchanged(a, b):
    if not b.exists():
        return False
    if a.read_bytes() == b.read_bytes():
        return True
    if a.suffix == ".png":
        # Some Pillow versions use different compression for identical images.
        from PIL import Image
        with Image.open(a) as x, Image.open(b) as y:
            return (x.mode == y.mode and x.size == y.size and x.getpalette() == y.getpalette()
                    and x.tobytes() == y.tobytes() and x.info.get("transparency") == y.info.get("transparency"))
    return False


def regenerate(work, groups):
    def seed(name):
        dst = work / name
        dst.parent.mkdir(parents=True, exist_ok=True)
        copyfile(ROOT / name, dst)

    for script in (ROOT / "tools").glob("*.py"):
        seed(script.relative_to(ROOT))
    (work / "src").mkdir()
    (work / "res").mkdir()
    outputs = []
    if "graphics" in groups:
        for name in ["res/title_mech.png", "res/palettes/level_a.pal", "res/sprite/cluster_walker.png"]:
            seed(name)
        manifest = (ROOT / "res/res_game.res").read_text()
        outputs.extend("res/" + p for p in re.findall(r'^SPRITE\s+\w+\s+"([^"]+)"', manifest, re.M))
        outputs.extend(["res/sprite/rocket.png", "res/sprite/cgren.png"])
    if "audio" in groups:
        manifest = (ROOT / "res/audio.res").read_text()
        outputs.extend("res/" + p for p in re.findall(r'^BIN\s+\w+\s+"([^"]+)"', manifest, re.M))
    for group in groups:
        for script in STAGES[group]:
            subprocess.run([sys.executable, str(work / "tools" / (script + ".py"))],
                           cwd=work, check=True)
    outputs.extend(p.relative_to(work) for p in (work / "src").iterdir() if p.is_file())
    for name in outputs:
        if not (work / name).is_file():
            raise FileNotFoundError(name)
    changed = 0
    for name in outputs:
        if not unchanged(work / name, ROOT / name):
            copyfile(work / name, ROOT / name)
            changed += 1
            print("Updated", name)
    print(f"Checked {len(outputs)} outputs, updated {changed}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("group", choices=[*STAGES, "all"])
    args = parser.parse_args()
    with TemporaryDirectory(prefix=".rk2-", dir=ROOT.parent) as temp:
        regenerate(Path(temp), list(STAGES) if args.group == "all" else [args.group])
