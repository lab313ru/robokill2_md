"""Build the Mega Drive cartridge with SGDK and finalize its ROM header."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent


def finalize():
    path = ROOT / "out/rom.bin"
    rom = bytearray(path.read_bytes())
    if not 512 < len(rom) <= 0x400000 or len(rom) % 2:
        raise ValueError("Invalid ROM size for a linear cartridge")
    # Switching in SRAM hides the upper cartridge window. Code and the
    # PCM driver must remain accessible during a save.
    symbols = (ROOT / "out/symbol.txt").read_text(errors="replace")
    addresses = {name: int(addr, 16) for addr, name in
                 re.findall(r"^([0-9a-fA-F]+)\s+[TRtr]\s+(\w+)", symbols, re.M)}
    if addresses.get("_etext", 0x400000) > 0x200000:
        raise ValueError("Cannot verify code below the SRAM window")
    manifest = (ROOT / "res/audio.res").read_text()
    for name, file in re.findall(r'^BIN\s+(\w+)\s+"([^"]+)"', manifest, re.M):
        pcm = (ROOT / "res" / file).read_bytes()
        start = addresses.get(name, 0x400000)
        if start + len(pcm) > 0x200000 or rom[start:start+len(pcm)] != pcm:
            raise ValueError(f"Cannot verify {name} below the SRAM window")
    rom[0x1a4:0x1a8] = (len(rom)-1).to_bytes(4, "big")
    total = (sum(rom[512::2])*256 + sum(rom[513::2])) & 0xffff
    rom[0x18e:0x190] = total.to_bytes(2, "big")
    path.write_bytes(rom)
    print(f"Built {path} ({len(rom):,} bytes, checksum {total:04X})")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, default=os.environ.get("GDK", ROOT.parent / ".local/sdk"))
    args = parser.parse_args()
    sdk = args.sdk.expanduser().resolve()
    if not (sdk / "makefile.gen").is_file() or not (sdk / "lib/libmd.a").is_file():
        parser.error("Set GDK or pass --sdk pointing to a built SGDK installation")
    if any(c.isspace() for c in str(sdk)):
        parser.error("Use an SGDK path without spaces")
    env = dict(os.environ, GDK=sdk.as_posix())
    if os.name == "nt":
        make = str(sdk / "bin/make.exe")
        env["PATH"] = str(sdk / "bin") + os.pathsep + env["PATH"]
    else:
        make = os.environ.get("MAKE") or shutil.which("gmake") or "make"
    subprocess.run([make, "-j1", "-f", (sdk / "makefile.gen").as_posix(), "release"],
                   cwd=ROOT, env=env, check=True)
    finalize()


if __name__ == "__main__":
    main()
