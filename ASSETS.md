# Rebuilding converted assets from a local PC copy

The [normal build](README.md#build-the-cartridge) uses the converted files in `genesis/res` and `genesis/src`. This guide is for contributors who want to repeat the conversions. Run commands at the repository root. On Windows substitute `py -3` for `python3`.

## Extract the PC game

1. Obtain your own copy of **RoboKill 2: Leviathan Five** as a standalone Flash projector (`.exe`) or a `.swf`. Leave it outside the checkout or in the ignored `pc/` directory.
2. Install Java and unpack [JPEXS Free Flash Decompiler](https://github.com/jindrapetrik/jpexs-decompiler/releases) with its libraries. The reference exports were produced with JPEXS 26.6.0.
3. Choose the command for your copy. Replace the path to `ffdec.jar` with the path in your installation.

```sh
python3 genesis/tools/extract_pc.py pc/robokill2.exe --ffdec /path/to/ffdec.jar
```

```sh
python3 genesis/tools/extract_pc.py pc/robokill2.swf --ffdec /path/to/ffdec.jar
```

For the projector, the helper reads the movie length from the eight-byte trailer and writes `analysis/robokill2.swf` without running the EXE. It supports the uncompressed FWS projector used for this port. The reference movie is 14,991,752 bytes without the projector trailer. If your projector uses a different format, use a standalone SWF. Omit `--ffdec` to extract just the movie.

The helper refuses to replace existing export directories. The converters read the following default paths.

| Path | Expected contents |
|---|---|
| `analysis/script/scripts/Levels/` | ActionScript room and template definitions |
| `analysis/script/scripts/Weapons/` | Damage, timing and upgrade definitions |
| `analysis/images/` | Original image exports with symbol names and numeric IDs |
| `analysis/sound/` | Original MP3 exports with numeric IDs |

If you prefer running JPEXS directly, the following commands reproduce the reference export layout for the extracted SWF.

```sh
java -jar /path/to/ffdec.jar -export script,text,binaryData analysis/script analysis/robokill2.swf
java -jar /path/to/ffdec.jar -export image analysis/images analysis/robokill2.swf
java -jar /path/to/ffdec.jar -export sound analysis/sound analysis/robokill2.swf
```

The reference export contained 3,249 ActionScript files, 2,284 images and 128 MP3s. Other game versions or export settings can change IDs and file names. Keep the raw directories and PC copies out of commits. `.gitignore` covers the paths above.

## Regenerate selected groups

Start with a clean working tree. The conversion script uses a temporary directory, validates the expected outputs and replaces changed files in the project. Review `git diff` before committing. The original title illustration, palette and cluster walker sheet in `genesis/res/` are inputs to the conversion.

### Levels and weapons

```sh
python3 genesis/tools/regenerate.py levels
```

This step uses the Python standard library. It regenerates level data, safe door landings and weapon tables.

### Graphics

Set `GDK` as described in the build guide. The graphics converter uses Java and `bin/apj.jar` from SGDK. The reference conversion used Python 3.12, Pillow 11.3.0 and NumPy 2.2.6.

```sh
python3 -m pip install Pillow==11.3.0 numpy==2.2.6
python3 genesis/tools/regenerate.py graphics
```

The generators create the intermediate sheets, HUD, menus, directional actors, projectile assembly and ending art. They keep the existing PNG when pixel indices, palette and transparency match.

### Audio

Install NumPy as above. Compile the small decoder using a host C compiler and the `minimp3.h` and `minimp3_ex.h` headers from [minimp3](https://github.com/lieff/minimp3). Use the path to the directory containing both headers.

On Linux or macOS run

```sh
mkdir -p .local
cc -O2 -I/path/to/minimp3 genesis/tools/decode.c -o .local/decode -lm
python3 genesis/tools/regenerate.py audio
```

On Windows with MinGW GCC run

```powershell
New-Item -ItemType Directory -Force .local
gcc -O2 -IC:\tools\minimp3 genesis/tools/decode.c -o .local/decode.exe -lm
py -3 genesis/tools/regenerate.py audio
```

Set `RK2_DECODER` to an absolute path to use an existing decoder built from `decode.c`. All three conversion groups can also run together with `python3 genesis/tools/regenerate.py all`.

## Verify the conversion

Build again with `python3 genesis/build.py` and run the [regression checks](README.md#check-the-build). The movement lookup table is independent of PC exports. Run `python3 genesis/tools/wander_steps.py` only when changing its generation rules.
