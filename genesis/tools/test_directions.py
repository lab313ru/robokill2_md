"""Check directional sheets and expanded cartridge after build.ps1."""
from pathlib import Path
import re
from PIL import Image
from math import isqrt

base = Path(__file__).resolve().parents[1]
res = base / "res"
rom = (base / "out/rom.bin").read_bytes()
symbols = (base / "out/symbol.txt").read_text()
assert 0x200000 < len(rom) <= 0x400000
assert int.from_bytes(rom[420:424], "big") == len(rom)-1
checksum = sum(rom[512::2])*256 + sum(rom[513::2])
assert checksum & 65535 == int.from_bytes(rom[398:400], "big")
audio = re.findall(r'BIN (\w+) "([^"]+)"', (res / "audio.res").read_text())
assert audio
for name, path in audio:
    offset = int(re.search(r"([a-f0-9]+) T "+name+r"\s", symbols)[1], 16)
    pcm = (res / path).read_bytes()
    assert offset+len(pcm) <= 0x200000 and rom[offset:offset+len(pcm)] == pcm, name
print(len(rom), "bytes, header, checksum and", len(audio), "audio samples passed")

sheets = (res / "res_game.res").read_text()
actors = (base / "src/enemies.c").read_text()
selector = actors.split("static const SpriteDefinition *enemy_sprite(u8 cls)\n{")[1].split("\n}")[0]
fixed = {"spr_nest", "spr_spawn", "spr_egg", "spr_vent"}
used = set(re.findall(r"return &(spr_\w+)", selector)) - fixed
for name in sorted(used):
    path, w, h = re.search(r'SPRITE '+name+r' "([^"]+)" (\d+) (\d+)', sheets).groups()
    w, h = int(w)*8, int(h)*8
    sheet = Image.open(res / path)
    assert sheet.height == h and sheet.width % (8*w) == 0, name
    count = sheet.width//w
    assert 8 <= count <= 255, name
    for i in range(count):
        assert sheet.crop((i*w, 0, (i+1)*w, h)).getbbox(), (name, i)
print(len(used), "directional sheets passed")
roots = (base / "src/distance_roots.h").read_text().split("{")[1]
assert list(map(int, re.findall(r"\d+", roots))) == [isqrt(i << 14) for i in range(8192)]
print("Distance table passed")
