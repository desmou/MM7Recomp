# Mega Man 7 Recomp

An unofficial native recompilation of **Mega Man 7** (SNES, USA), built on
[SNESRecomp](https://github.com/RetroPortingToolKit/snesrecomp) and the
[recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui) launcher.

This is a fork of [omegakatana92/Mega-Man-7-Recomp](https://github.com/omegakatana92/Mega-Man-7-Recomp),
the original Mega Man 7 port. This fork moves the project onto the current
SNESRecomp title layout and adds optional widescreen support.

> **You must supply your own legally obtained Mega Man 7 (USA) ROM.** No ROM
> data, and no code generated from it, is distributed in this repository or in
> any release. Recompiled C is generated locally from your own copy.

Mega Man and Mega Man 7 are trademarks and copyrights of Capcom. This project
is not affiliated with or endorsed by Capcom.

## Status

- Boots and plays through the attract sequence, title screen and opening
  stage. Most game code currently runs through SNESRecomp's interpreter tier.
- Widescreen (experimental): 16:9, 21:9 and 32:9 from the Mods page. Stage
  backgrounds fill the margins from the stage's own level data, room walls
  are reflected where the level ends, the HUD hugs the screen edges, and
  enemies spawn and despawn beyond the wider view. Screens the level data
  does not describe (title, menus, stage select, some transitions) stay 4:3.
  With widescreen off the game is bit-identical to the unmodified
  recompilation.
  - Checked: the opening stage, and the start of all eight robot master
    stages. Not yet checked: Wily stages, bosses, later sections.
  - Known issues: in Turbo Man's stage the life bar is drawn twice with HUD
    anchoring on (turn anchoring off on the Mods page as a workaround), and
    some margins there show broken tiles where the stage animates its
    tilemap.
- Full-game validation: not done.

## Playing a release

Release zips are SNESRecomp *setup packs*. They contain no game code. On first
launch the launcher asks for your ROM, verifies it, generates the native code
on your machine, builds it, and relaunches into the game.

Expected ROM: `Mega Man 7 (USA).sfc`

| | |
|---|---|
| CRC32 | `2d947536` |
| SHA-256 | `a255fec32453739903a1954149f19bc9658f4a415600b44badf1d4e5e13a16f9` |

## Building from source (Windows)

Requirements: Git, Python 3.11+, Rust (rustup), and MSYS2 with
`mingw-w64-x86_64-gcc`, `mingw-w64-x86_64-cmake` and `mingw-w64-x86_64-ninja`.
SNESRecomp requires MinGW GCC/G++ on Windows (MSVC is rejected).

```sh
git clone --recurse-submodules https://github.com/desmou/MM7Recomp.git
cd MM7Recomp
bash tools/regen.sh --rom "/path/to/Mega Man 7 (USA).sfc"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

`tools/regen.sh` verifies the ROM, generates `src/gen/*.c` and re-syncs
`recomp/funcs.h`. Both are git-ignored and must never be committed.

Run `build/MegaMan7SNESRecomp` to open the launcher, or pass the ROM path
to skip it.

## Layout

| Path | What lives there |
|---|---|
| `recomp/` | Analysis input: `bank*.cfg`, `symbols.toml` |
| `rom_identity.txt` | ROM digests, read by the build, `tools/regen.sh` and CI |
| `src/` | Title host code: `main.c`, `game_rtl.c` |
| `src/gen/` | Generated C (never committed) |
| `snesrecomp/`, `recomp-ui/` | Framework submodules, pinned |
| `.github/workflows/release.yml` | Builds and publishes setup-pack releases |

## License

This project's own source is licensed under the PolyForm Noncommercial
License 1.0.0 (`LICENSE`). SNESRecomp is also licensed under PolyForm
Noncommercial 1.0.0, with the additional permissions in
`snesrecomp/PERMISSIONS.md`: the software and games built with it must be free
to download and play. Third-party components keep their own licenses; see
`snesrecomp/THIRD_PARTY_ATTRIBUTION.md` and `recomp-ui/LICENSE`. None of these
cover Capcom's game, which is not distributed here.

## Credits

- [omegakatana92](https://github.com/omegakatana92): original Mega Man 7 Recomp.
- Matthew Stanley and RetroPortingToolKit: SNESRecomp and recomp-ui.
