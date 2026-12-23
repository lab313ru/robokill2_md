"""Read a local Flash projector without executing it and export PC inputs."""
import argparse
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def projector_movie(data):
    # The standalone player appends a projector marker and a little-endian
    # movie size. Do not assume a fixed Windows executable header length.
    if data[-8:-4] != b"\x56\x34\x12\xfa":
        raise ValueError("No Flash projector footer. Supply the original SWF instead.")
    length = int.from_bytes(data[-4:], "little")
    if not 8 <= length <= len(data)-8:
        raise ValueError("Invalid embedded movie length")
    movie = data[-8-length:-8]
    if movie[:3] != b"FWS" or int.from_bytes(movie[4:8], "little") != length:
        raise ValueError("Expected an uncompressed Flash movie with a matching length")
    return movie


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path, help="Your own RoboKill 2 projector EXE or SWF")
    parser.add_argument("--ffdec", type=Path, help="Path to JPEXS ffdec.jar to export assets")
    parser.add_argument("--output", type=Path, default=ROOT / "analysis")
    args = parser.parse_args()
    game = args.game.expanduser().resolve()
    output = args.output.resolve()
    if game.suffix.lower() == ".swf":
        movie = game
    else:
        data = projector_movie(game.read_bytes())
        output.mkdir(parents=True, exist_ok=True)
        movie = output / "robokill2.swf"
        if movie.exists() and movie.read_bytes() != data:
            parser.error(f"Refusing to overwrite a different movie at {movie}")
        if not movie.exists():
            movie.write_bytes(data)
    print(f"Movie: {movie}")
    if args.ffdec:
        jar = args.ffdec.expanduser().resolve()
        if not jar.is_file():
            parser.error(f"Missing JPEXS jar: {jar}")
        jobs = [("script,text,binaryData", "script"), ("image", "images"), ("sound", "sound")]
        for _, folder in jobs:
            path = output / folder
            if path.exists() and any(path.iterdir()):
                parser.error(f"Existing export at {path}. Choose a fresh --output directory.")
        output.mkdir(parents=True, exist_ok=True)
        for kind, folder in jobs:
            subprocess.run(["java", "-jar", str(jar), "-export", kind,
                            str(output / folder), str(movie)], check=True)
        for folder, pattern in [("script/scripts/Levels", "*.as"), ("images", "*.png"), ("sound", "*.mp3")]:
            if not any((output / folder).glob(pattern)):
                raise SystemExit(f"Missing {pattern} in {output / folder}")


if __name__ == "__main__":
    main()
