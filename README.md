# True Love — Native Engine Reimplementation

A native reimplementation of the engine used by the Windows visual novel True Love, currently supporting Linux, Windows, and Nintendo Switch.

The project aims to preserve compatibility with the original game resources while allowing the game to run natively on modern platforms.

## Project Status

**Version: 0.2.0**

The engine is functional and supports gameplay using both the English and German game resources.

All 66 script opcodes used by the original English and German script archives have been implemented. However, complete gameplay compatibility and exact behavioral equivalence with the original engine have not yet been verified.

## Features

- Direct compatibility with original True Love game resources.
- English and German language support.
- Reproduction of the original graphics, fonts, animations, and sound.
- Compatibility with original saved games and unlocked endings.
- Windowed and fullscreen gameplay on desktop platforms.
- Mouse, keyboard, controller, and touchscreen input.
- Configurable integer, aspect-preserving, and stretched display scaling.

## Supported Platforms

| Platform | Status |
|---|---|
| Linux | Working |
| [Windows](#windows) | Working |
| [Nintendo Switch](#nintendo-switch) | Working |
| macOS | Untested |

## Building

Build the engine using GNU Make. By default, `make` builds the Linux release version.

### Build dependencies

- C99-compatible compiler
- GNU Make
- pkg-config
- [SDL2](https://www.libsdl.org/)
- [FreeType 2](https://freetype.org/)
- Fontconfig (optional)

TinySoundFont is included in the source tree.

### Platforms

| Command | Target platform |
|---|---|
| `make` | Linux (default) |
| `make linux` | Linux |
| `make windows` | [Windows (x86-64)](#windows) |
| `make switch` | [Nintendo Switch](#nintendo-switch) |

### Windows

Building for Windows requires MinGW-w64, GNU Make, pkg-config, curl, tar, sha256sum, and a POSIX shell environment.

Build the required dependencies (SDL2 and FreeType):

```sh
./scripts/build-windows-deps.sh
```

The script automatically downloads, verifies, builds, and installs dependencies into `win64-deps/`. Existing installations are reused unless `FORCE=1` is specified.

Build the engine:

```sh
make windows
```

The dependency directory (`WINDOWS_DEPS`), compiler prefix (`CROSS_COMPILE`), and parallel build jobs (`JOBS`) can be overridden through environment variables.

Fontconfig is disabled by default for Windows builds. `SDL2.dll` must accompany the executable at runtime.

### Nintendo Switch

Building for Nintendo Switch requires [devkitPro](https://devkitpro.org/) with devkitA64, libnx, SDL2, and FreeType.

Install the required packages using devkitPro's package manager:

```sh
dkp-pacman -S switch-dev switch-sdl2 switch-freetype switch-harfbuzz
```

Ensure the devkitPro environment is configured:

```sh
export DEVKITPRO=/opt/devkitpro
export DEVKITA64="$DEVKITPRO/devkitA64"
export PATH="$DEVKITA64/bin:$PATH"
```

Build the application:

```sh
make switch
```

The resulting homebrew executable will be located at:

```text
build/switch/release/fc0-midi1/truelove.nro
```

Copy `truelove.nro` to a directory under `/switch/` on your SD card alongside the original [game data](#game-resources), compatible [fonts](#fonts) in the `fonts/` directory, and `soundfont.sf2` for [MIDI playback](#music).

Launch the application through the Homebrew Menu.

Both touchscreen and controller input are supported.

### Build configurations

The build configuration can be selected using `CONFIG`.

| Configuration | Description |
|---|---|
| `release` | Optimized build (default) |
| `debug` | Debug build |
| `sanitize` | Address and undefined behavior sanitizers (supported platforms only) |

For example:

```sh
make CONFIG=debug
make windows CONFIG=debug
make switch CONFIG=debug
make CONFIG=sanitize
```

The `make debug` and `make sanitize` shorthand targets are also available.

### Optional features

| Option | Description | Default |
|---|---|---|
| `HAVE_FONTCONFIG` | Enable Fontconfig font discovery | Platform-dependent |
| `HAVE_MIDI` | Enable MIDI playback | Enabled |

Set an option to `0` to disable it or `1` to enable it, where supported by the target platform.

For example:

```sh
make HAVE_FONTCONFIG=0
make HAVE_MIDI=0
make linux CONFIG=debug HAVE_MIDI=0
```

### Cleaning

To remove generated build files:

```sh
make clean
```

## Game Resources

This project does not include the original game resources. You must supply files from your own copy of True Love.

| File | Purpose |
|---|---|
| DATE | English scripts |
| DATG | German scripts |
| MRS | Images and animation resources |
| EFF | Sound effects |
| MIDI | Music |
| SAVE | Saved game data |
| END | Unlocked ending data |

Missing SAVE and END files are automatically initialized. Existing files are preserved and used by the engine.

The original Windows executable is not required.

Back up existing SAVE and END files before using them with an alpha version of this engine.

## Running

The engine searches the current working directory for game resources by default.

Example directory layout:

```text
game/
├── truelove
├── DATE
├── DATG
├── MRS
├── EFF
├── MIDI
├── SAVE
├── END
├── soundfont.sf2
└── fonts/
    ├── initial.fon
    ├── normal.fon
    └── bold.ttf
```

From the game directory:

```sh
./truelove
```

On Windows, use `truelove.exe` instead of `./truelove` in the examples below. Place `SDL2.dll` alongside the executable.

Alternatively, specify a separate resource directory:

```sh
./truelove --data-dir /path/to/game
```

Run using German scripts:

```sh
./truelove --language de
```

## Fonts

The original game uses three different Windows font modes. The following font files have been tested against the original game running under Windows 98 and provide the closest visual match found so far.

| Font mode | Font face | Original filename | Engine filename |
|---|---|---|---|
| Initial | MS Serif | `SERIFE.FON` | `initial.fon` |
| Normal | Courier | `COURE.FON` | `normal.fon` |
| Bold | Courier New Bold | `COURBD.TTF` | `bold.ttf` |

Place these files in the `fonts` directory, renaming them as indicated above.

```text
fonts/
├── initial.fon
├── normal.fon
└── bold.ttf
```

Using the original raster fonts is recommended for accurate character spacing, line wrapping, and visual fidelity.

The engine also supports alternative fonts in TTF, OTF, TTC, FON, FNT, BDF, and PCF formats, subject to FreeType support.

A generic `font.ttf` may be supplied as a fallback. When built with Fontconfig support, the engine can also attempt to locate suitable system fonts.

Microsoft fonts are not included with this project. Users must obtain them from a legally licensed source.

## Music

MIDI playback is implemented using [TinySoundFont](https://github.com/schellingb/TinySoundFont) and requires a compatible SF2 SoundFont.

The engine has been developed and tested using [GeneralUser GS](https://schristiancollins.com/generaluser.php) by S. Christian Collins, which is the recommended SoundFont.

Download GeneralUser GS, extract the SF2 file, and rename it to `soundfont.sf2` in the current working directory.

Alternatively, specify a SoundFont directly:

```sh
./truelove --soundfont /path/to/GeneralUser-GS.sf2
```

Other compatible SF2 SoundFonts may work, but instrument balance and playback quality may differ.

## Controls

| Mouse/Keyboard | Controller | Action |
|---|---|---|
| Left mouse button | A | Advance dialogue / select option |
| Right mouse button | B | Go back / cancel |
| Arrow keys | D-pad / Left analog stick | Navigate options |
| Enter / Space / Escape | A | Advance dialogue / confirm |
| Backspace | B | Go back / cancel |
| F11 | Left stick click (L3) | Toggle fullscreen (desktop only) |
| F10 | Right stick click (R3) | Cycle scaling mode |
| Ctrl+Q | — | Quit (desktop only) |

Holding Enter, Space, or Escape repeatedly advances dialogue, matching the behavior observed in the original game.

### Scaling modes

- **Integer:** Pixel-perfect integer scaling.
- **Aspect:** Maximize screen usage while preserving the original aspect ratio.
- **Stretch:** Fill the entire screen regardless of aspect ratio.

The selected scaling mode is automatically saved in `truelove.ini` in the game resource directory.

## Command-Line Options

| Option | Description |
|---|---|
| `--data-dir PATH` | Game resource directory |
| `--language en` | English scripts (default) |
| `--language de` | German scripts |
| `--script FILE` | Override the initial script |
| `--soundfont PATH` | SoundFont file |
| `--font-dir PATH` | Font directory |
| `--save PATH` | Override the SAVE file location |
| `-q`, `--quiet` | Suppress informational logging |
| `-v` | Increase logging verbosity |
| `-vv` | Enable trace logging |
| `--verbose LEVEL` | Set logging verbosity from 0–3 |
| `--help` | Display usage information |

## Known Limitations

- Not all story routes and endings have been tested.
- Some engine behaviors are approximations of the original implementation.
- Font appearance depends on the available fonts.

### Cross-Language Save Compatibility

Saved games are not interchangeable between the English and German versions. This limitation also exists in the original Windows game.

The original SAVE format stores script offsets that differ between language versions. Loading a save created in another language may result in incorrect gameplay behavior or script execution errors.

If you wish to play both language versions, use separate SAVE files:

```sh
./truelove --language en --save SAVE.EN
./truelove --language de --save SAVE.DE
```

By default, both language versions use the original `SAVE` filename.

## Roadmap

- Complete gameplay compatibility testing
- Improve visual and timing fidelity
- Port to other systems
- Investigate macOS support
- Improve portability across desktop platforms
- Establish automated regression tests
- Package a font that matches the Windows fonts as closely as possible.

## Disclaimer

This is an unofficial engine reimplementation and is not affiliated with the original game developers or publishers.

Original game assets, characters, music, dialogue, and other copyrighted content remain the property of their respective rights holders.

Users must supply their own legally obtained game resources.

## Development and AI Transparency

This project was developed through a combination of manual reverse engineering, AI-assisted analysis, code generation, and hands-on testing.

AI was used extensively to assist with:

- Analyzing disassembled x86 machine code.
- Reverse engineering original resource formats and script opcodes.
- Reconstructing engine behavior in portable C.
- Generating, reviewing, and refactoring implementation code.
- Diagnosing compatibility issues.
- Preparing documentation.

Development has been guided by direct inspection of the original executable and game resources, with iterative testing against the original game running under Windows 98.

AI-generated code and interpretations are not assumed to be correct. Implementations have been refined through practical testing, comparison with the original engine, and manual investigation of discrepancies.

Although substantial functionality has been verified, the project remains an alpha-quality implementation and may contain errors or incomplete interpretations of the original engine's behavior.

## License

This project is licensed under the GNU General Public License, version 2 or (at your option) any later version (GPL-2.0-or-later). See the [LICENSE](LICENSE) file for details.

The original game's assets, scripts, music, and translations are not covered by this license and remain the property of their respective copyright holders.

### Third-party software

This project includes the following third-party libraries, which retain their original licenses:

- [TinySoundFont](https://github.com/schellingb/TinySoundFont) — MIT License.
- TinyMidiLoader — Zlib License.

Their respective copyright and license notices are retained in the original source files under `third_party/tinysoundfont/`.
