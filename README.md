# RoboKill 2 · Leviathan Five

A fan-made port for Sega Mega Drive / Genesis, written in C and 68000 assembly using [SGDK](https://github.com/Stephane-D/SGDK). The campaign includes twelve missions, four weapon mounts, equipment upgrades and battery-backed saves.

The repository includes converted Mega Drive graphics, PCM samples, room data and weapon tables. **You can build the ROM from a clean checkout without the PC game.** Only contributors who want to regenerate the conversions need a separate copy of the PC game.

[Controls and gameplay](genesis/README.md) · [Asset extraction and conversion](ASSETS.md) · [Performance measurements](genesis/preview/crowded-rooms.md)

## Screenshots

| Title screen | Docking bay |
|:---:|:---:|
| ![RoboKill 2 title screen with New Game selected](images/robokill2_md001.png) | ![Mech collecting coins beside the shop](images/robokill2_md003.png) |
| **Blaster fire** | **Close combat** |
| ![Twin blasters firing down a corridor between pits](images/robokill2_md007.png) | ![Mech fighting enemies around open pits and a barrel](images/robokill2_md009.png) |
| **Sector map** | **Inventory** |
| ![Zone 1 map showing locked rooms and warp pads](images/robokill2_md004.png) | ![Two level 1 blasters equipped in the inventory](images/robokill2_md005.png) |
| **Equipment shop** | **Controls** |
| ![Equipment shop with a shield repair selected](images/robokill2_md006.png) | ![First of six controller layouts showing the A, B and C bindings](images/robokill2_md010.png) |

## Build the cartridge

Run the commands below from the repository root. Use a project directory and an SDK directory without spaces. Set `GDK` to the SDK root containing `makefile.gen`, `bin/rescomp.jar`, `inc/genesis.h` and `lib/libmd.a`. You can also pass `--sdk PATH` directly to `genesis/build.py`.

The driver runs SGDK in release mode, checks the SRAM address range and PCM placement, then sets the ROM length and checksum. Open **`genesis/out/rom.bin`** in a Mega Drive emulator. The build requires Python 3.10+ and Java on PATH. The Python build driver uses only the standard library.

### Windows

The reference build used the Windows [SGDK 2.11 release](https://github.com/Stephane-D/SGDK/releases), Python 3.12 and Java 25. Extract the complete SGDK archive so its compiler, DLLs and tools stay together. In PowerShell run

```powershell
$env:GDK = "C:\SGDK"
py -3 genesis/build.py
```

Alternatively run `.\genesis\build.ps1 -Sdk C:\SGDK`. If the compiler reports missing DLLs, check that the SDK’s complete `bin` directory is present. The driver puts that directory first on PATH for the build.

### Linux

Install Python 3, a JDK, GNU Make and a native Motorola 68000 ELF toolchain with GCC and binutils. Use SGDK 2.11 with `libmd.a` built by a compatible compiler. The SDK's Unix make rules look for `m68k-elf-gcc`, `m68k-elf-nm` and `m68k-elf-objcopy` on PATH. [MarsDev](https://github.com/andwn/marsdev) is one way to obtain a native cross-toolchain. Adjust the paths to match your installation.

```sh
export GDK="$HOME/sgdk"
export PATH="$HOME/m68k-elf/bin:$PATH"
m68k-elf-gcc --version
java -version
python3 genesis/build.py
```

If your toolchain uses another compatible ELF prefix, set `PREFIX` including its trailing hyphen. When using a native SGDK source tree, build the release library first with `make -C "$GDK" -f makelib.gen release` using the tools required by that SGDK distribution.

### macOS

Use the Linux procedure with a macOS-native 68000 ELF toolchain, a matching SGDK library and GNU Make. The driver prefers `gmake` when available. With Homebrew, `brew install python openjdk make` provides the host tools. Make sure `java` and the cross-compiler are on PATH, then run `MAKE=gmake python3 genesis/build.py`.

Only the Windows build has been verified for this release. Linux and macOS use the Unix build rules in SGDK and require a working native toolchain. Compiler and linker versions may affect the resulting ROM.

## Check the build

The Python checks use the generated cartridge and the supplied source data. Install Pillow in your Python environment for the graphics checks. The combat, spawn, timing and explosion checks also need a host C compiler named `gcc` or set via `CC`. On Windows, use `py -3` in place of `python3`.

```sh
python3 genesis/tools/test_directions.py
python3 genesis/tools/test_routes.py
python3 genesis/tools/test_spawns.py
python3 genesis/tools/test_combat.py
python3 genesis/tools/test_enemy_timing.py
python3 genesis/tools/test_blasts.py
```

## Project layout

| Path | Contents |
| --- | --- |
| `genesis/src/` | Game logic, rendering, boot header, level and graphics tables |
| `genesis/res/` | SGDK manifests, converted sprite sheets, sound and movement data |
| `genesis/tools/` | Optional conversion scripts and regression checks |
| `genesis/preview/` | Controls screenshot and benchmark notes |

## Credits

Original game by RockSolid Arcade. Mega Drive port by DrMefistO and ChatGPT, 2026. This is an unofficial fan project. Original game artwork, audio, names and other game content belong to their respective owners. SGDK and the other build tools are distributed separately under their own terms.
