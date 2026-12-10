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

- Boots and plays through the attract sequence, title screen and stages. Most
  game code currently runs through SNESRecomp's interpreter tier.
- Full-game validation (a complete playthrough) has not been done.

## Widescreen (experimental)

Widescreen is off by default. Turn it on from the launcher's **Mods** page:
enable **Widescreen**, then choose the *Aspect ratio* (Fit to screen, 16:9, 21:9 or 32:9).

- Stage backgrounds fill the margins from the stage's own level data, so the
  extra view shows what is really there. Where a room ends, the margin shows
  the room wall instead of the next room.
- The life, weapon and boss bars move out to the screen edges (can be turned
  off with *HUD anchoring: Center* on the Mods page).
- Enemies spawn and despawn beyond the wider view rather than popping in
  inside it.
- Screens the level data does not describe stay 4:3 with black side bars:
  title, menus, stage select, some transitions, and screens that redraw
  their own tilemap (most of Turbo Man's stage).
- With widescreen off the game is bit-identical to the unmodified
  recompilation.

What has been checked, at 16:9 unless noted:

- A new game from power-on: the title, both opening scenes and the opening
  stage up to the mid-boss, at 16:9, 21:9, 32:9 and an in-between "Fit to
  screen" width.
- All eight robot master stages from the start (also at 32:9) and from each
  checkpoint, and the boss fights of all of them reached that way.
- The Wily fortress stages from their start (reached by setting the stage
  number), including a Bass fight and a robot master rematch.
- Not checked: the Robot Museum, the final Wily fights, the ending, the
  weapon energy bar, and every room of every stage.

Known issues:

- Turbo Man's stage is mostly shown at 4:3 (see above), and its life bar
  stays at its native position: in that stage the renderer could draw an
  anchored bar twice, an engine issue that has been reported.
- Wider views keep more enemies alive at once. At 32:9 the stage openings
  peaked at 12 of the game's 16 enemy slots; a crowded room could still run
  out, in which case the game skips spawning the extra enemy.

Troubleshooting switches (environment variables, for testing; each turns off
one widescreen behaviour and is not needed for normal play):

| Variable | Effect when set to `0` |
|---|---|
| `SNESRECOMP_WS_SPAWN` | Enemies spawn at the original 4:3 distance |
| `SNESRECOMP_WS_CULL` | Enemies despawn at the original 4:3 distance |
| `SNESRECOMP_WS_ROOM_EDGES` | Margins show the next room instead of the wall |
| `SNESRECOMP_WS_BG_AUDIT` | Skips the check that keeps redrawn screens at 4:3 |
| `SNESRECOMP_WS_HUD_STAGE_GUARD` | Anchors the HUD in Turbo Man's stage too |

`SNESRECOMP_WS_EXTRA=<pixels>` fixes the width added to each side, whatever
the window size (43 is 16:9, 96 is 21:9, 213 is 32:9).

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
| `src/` | Title host code: `main.c`, `game_rtl.c`, widescreen (`mm7_widescreen.c`, `mm7_background.c`) |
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
