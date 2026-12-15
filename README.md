# Mega Man 7 Recomp

[![GitHub stars](https://img.shields.io/github/stars/desmou/MM7Recomp?style=flat)](https://github.com/desmou/MM7Recomp)
[![Latest release](https://img.shields.io/github/v/release/desmou/MM7Recomp?label=release&color=blue)](https://github.com/desmou/MM7Recomp/releases/latest)
[![PolyForm Noncommercial 1.0.0](https://img.shields.io/badge/license-PolyForm--Noncommercial--1.0.0-blue)](LICENSE)

**Mega Man 7** for Super Nintendo runs natively on PC using a copy you build from your own ROM, with optional widescreen. Windows x64 and Linux x64 are supported. [Download the latest release](https://github.com/desmou/MM7Recomp/releases/latest) · [1.1.2 release notes](release/notes-1.1.2.md)

<a href="https://recomplauncher.com/game/mm7recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

> **Mega Man 7 (USA) ROM required.** Use `Mega Man 7 (USA).sfc`, 2,097,152 bytes, CRC32 `2d947536`. The downloads contain no game data and no code generated from it. Setup builds the game on your computer from your own copy.

## What you need

A 64-bit Intel or AMD PC running Windows 10 or later, or Linux, with a writable folder and about 2 GB free. The download includes its own build tools.

## Set it up

### 1. Install the game

1. Extract the download for your system (a `.zip` on Windows, a `.tar.xz` on Linux) into a writable folder with a short path, such as `C:\Games`.
2. Open **MegaMan7SNESRecomp** and choose your ROM when the launcher asks for it. The launcher checks that it is the USA release.
3. Choose **Generate & rebuild**. The launcher builds the game from your ROM, which takes a few minutes, and then starts it.

The playable game is written to the `build` folder. Start it from there afterwards.

**Using RecompLauncher.** Extract the download for your system to a library folder, keeping `recomplauncher.json` beside **MegaMan7SNESRecomp**. In RecompLauncher, enable **Settings → Developers → Developer tools**, then choose **Add a build** and select that folder. In Easy Setup, choose your ROM and start the build. Play opens the game directly, and the game page offers Widescreen, Aspect ratio, HUD anchoring and Window mode. RecompLauncher can back up `build/saves`, `build/config.ini` and `build/keybinds.ini`.

### 2. Turn on widescreen (optional)

Widescreen is off when you first install. Open the launcher's **Mods** page, enable **Widescreen** and choose the **Aspect ratio**: Fit to screen, 16:9, 21:9 or 32:9. [What widescreen changes](#widescreen-experimental)

### 3. Play

Start the game from the launcher. Mega Man 7 saves with passwords, as on the console. Save states and rewind are also available: see [Controls](#controls).

### If something goes wrong

- If the ROM is rejected, check its region and CRC32 against the values above and choose your file again.
- If the build stops, open `build/snesrecomp_rebuild.log`. Move the folder nearer the drive root if the log names a path that is too long, then run setup again.
- If a scene looks wrong in widescreen, turn **Widescreen** off on the **Mods** page. With it off, the picture is identical to the original recompilation. Please report the stage, the aspect ratio and a screenshot.

### Updating

Unzip the new release into a new folder and set it up with your ROM. To keep your settings and save states, copy `build/config.ini`, `build/keybinds.ini` and the `build/saves` folder from the old folder into the new one after setup.

## Saves and removal

Everything the game writes stays in its own folder.

| File | Contents |
| --- | --- |
| `build/saves/` | Save states |
| `build/config.ini` | Settings, including widescreen |
| `build/keybinds.ini` | Keyboard bindings |
| `build/snesrecomp_rebuild.log` | The last build's log |

To remove the game, back up those files if you want them and delete the folder. A release whose build tools were downloaded during setup keeps them in `.local/share/retcomm/toolchains` under your user folder, which you can delete too.

## Widescreen (experimental)

- Stage backgrounds fill the margins from the stage's own level data, so the extra view shows what is really there. Where a room ends, the margin shows the room wall, never the next room.
- The life, weapon and boss bars move to the screen edges. Choose **HUD anchoring: Center** on the **Mods** page to keep them in place.
- Enemies, moving platforms and hazards appear and disappear beyond the wider view, and are drawn across its full width. Shots fly to the edge of the view. A few kinds still appear at the original distance (see Known limitations).
- Screens the level data does not describe stay 4:3 with black side bars: the title, menus, stage select, some transitions, and screens that redraw their own tilemap.
- With widescreen off, the game is identical to the unmodified recompilation.

These checks ran at 16:9 unless noted.

- A new game from power-on: the title, both opening scenes and the opening stage up to the mid-boss, at 16:9, 21:9, 32:9 and an in-between Fit to screen width.
- All eight robot master stages from the start (also at 32:9) and from each checkpoint, and the boss fights reached that way.
- The Wily fortress stages from their start, including a Bass fight and a robot master rematch.

### Troubleshooting switches

Each environment variable turns off one widescreen behaviour when set to `0`. They are for testing and are not needed for normal play.

| Variable | Effect when set to `0` |
| --- | --- |
| `SNESRECOMP_WS_SPAWN` | Enemies, platforms and hazards spawn at the original 4:3 distance |
| `SNESRECOMP_WS_SPAWN_OBJECTS` | Platforms and hazards spawn at the original 4:3 distance; enemies are unaffected |
| `SNESRECOMP_WS_SPRITES` | Sprites are drawn only inside the original 4:3 area |
| `SNESRECOMP_WS_SHOTS` | Shots disappear at the edges of the original 4:3 area |
| `SNESRECOMP_WS_CULL` | Enemies despawn at the original 4:3 distance |
| `SNESRECOMP_WS_ROOM_EDGES` | Margins show the next room instead of the wall |
| `SNESRECOMP_WS_BG_AUDIT` | Skips the check that keeps redrawn screens at 4:3 |
| `SNESRECOMP_WS_HUD_STAGE_GUARD` | Anchors the HUD in Turbo Man's stage too |

`SNESRECOMP_WS_EXTRA=<pixels>` fixes the width added to each side, whatever the window size: 43 is 16:9, 96 is 21:9 and 213 is 32:9.

## Achievements

The game can report achievements to RecompLauncher through [Recomp Achievements](https://github.com/elripalda/RecompAchievements). RecompLauncher sends the game a list of rules, and the game checks them against the game's memory once per frame. There is no achievement list for Mega Man 7 yet, so nothing unlocks today.

Started without RecompLauncher, this does nothing. Loading a save state or rewinding marks the rest of the session as Casual, so those unlocks do not count on leaderboards. To turn the feature off completely, set the environment variable `MM7_ACHIEVEMENTS=0`.

## Controls

| Super Nintendo button | Default keyboard | Controller |
| --- | --- | --- |
| D-pad | Arrow keys | D-pad |
| A | X | East face button |
| B | Z | South face button |
| X | S | North face button |
| Y | A | West face button |
| L / R | C / V | Shoulder buttons |
| Start | Enter | Start |
| Select | Right Shift | Back |

**Alt+Enter** switches fullscreen. **Shift+F1** to **Shift+F10** save a state and **F1** to **F10** load one; **F11** opens the save-state menu and **F12** rewinds. **Tab** fast-forwards, **P** pauses and **Ctrl+R** resets.

Rebind the keyboard in `build/keybinds.ini` and the controller in the `[GamepadMap]` section of `build/config.ini`, then restart the game.

### Rumble

A controller with motors rumbles during play. The Super Nintendo had no rumble, so these effects are new, and the game itself is unchanged. They are the same as in [Mega Man V Recomp](https://github.com/desmou/MMVRecomp):

| Event | Rumble |
| --- | --- |
| Boss destroyed | Strong, 1.2 s |
| Mega Man destroyed | Strong, 0.6 s |
| Mega Man hit | Medium, 0.15–0.25 s, stronger for bigger hits |
| Fully charged shot | Light, 0.1 s |
| Boss hit | Very light tap |
| Enemy destroyed | Very light tap, at most one every 12 frames |

A stronger rumble is never cut short by a weaker one. Every connected controller rumbles.

Rumble is on at Medium strength. To change it, open the launcher's **Mods** page and use the **Rumble** entry: turn it off or choose Low, Medium or High. The same settings are `Rumble` (1 or 0) and `RumbleStrength` (60, 100 or 130, in percent) under `[MegaMan7]` in `build/config.ini`. Setting the environment variable `MM7_RUMBLE=0` turns it off for one run, and `MM7_RUMBLE_LOG=1` prints each effect to the console, including the ones that would have played while rumble is off.

## Known limitations

- A complete playthrough has not been done. The Robot Museum, the final Wily fights, the ending and the weapon energy bar have not been checked in widescreen.
- Checkpoints, boss fights and the Wily stages were checked at 16:9 only.
- Turbo Man's stage is mostly shown at 4:3, because the stage redraws its own background and the margins can't be filled reliably. Its life bar stays at the original position there.
- Some things still appear at the original 4:3 distance: enemies that remove themselves when they are off the original screen, enemies released by another object (such as a dispenser), and story characters and pickups.
- Wider views keep more enemies alive at once. At 32:9 the stage openings peaked at 12 of the game's 16 enemy slots. In a crowded room the game may skip spawning an extra enemy.
- RecompLauncher setup has been tested by running its setup and start steps directly on Windows. It has not yet been tested inside RecompLauncher or on Linux.
- The Linux download has been built but not played. macOS downloads will follow once they have been tested on a Mac.
- Most game code currently runs through SNESRecomp's interpreter.

## Building from source

On Windows you need Git, Python 3.11 or newer, Rust (rustup), and MSYS2 with `mingw-w64-x86_64-gcc`, `mingw-w64-x86_64-cmake` and `mingw-w64-x86_64-ninja`. SNESRecomp requires MinGW GCC on Windows.

```sh
git clone --recurse-submodules https://github.com/desmou/MM7Recomp.git
cd MM7Recomp
bash tools/regen.sh --rom "/path/to/Mega Man 7 (USA).sfc"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

`tools/regen.sh` verifies the ROM, generates `src/gen/*.c` and re-syncs `recomp/funcs.h`. Git ignores both, and they must never be committed. Run `build/MegaMan7SNESRecomp` to open the launcher, or pass the ROM path to skip it.

| Path | What lives there |
| --- | --- |
| `recomp/` | Analysis input: `bank*.cfg`, `symbols.toml` |
| `rom_identity.txt` | ROM digests, read by the build, `tools/regen.sh` and CI |
| `src/` | Title host code: `main.c`, `game_rtl.c` and widescreen (`mm7_widescreen.c`, `mm7_background.c`) |
| `src/gen/` | Generated C, never committed |
| `snesrecomp/`, `recomp-ui/` | Pinned framework submodules |
| `release/` | Release notes |
| `src/mm7_achievements.c`, `third_party/rl-achievements` | Recomp Achievements hooks and the library they use |
| `src/mm7_rumble.c`, `src/mm7_rumble_detect.c`, `tests/` | Controller rumble, and its test (`-DMM7_TESTS=ON`, then `ctest`) |
| `recomplauncher.json`, `scripts/launcher_*` | RecompLauncher profile, with its setup and start steps |
| `.github/workflows/release.yml` | Builds and publishes the downloads |

## Contributing

Report the release version, your system, the stage and room, the aspect ratio and HUD anchoring, and steps to reproduce the issue, with a screenshot if you can. Keep the ROM, generated game code and save states private. Remove personal paths from log excerpts.

Submit original or appropriately licensed source. Run the game at 4:3 and in widescreen before you send a change to `src/mm7_widescreen.c` or `src/mm7_background.c`, and give each new widescreen behaviour its own switch.

## License

Copyright © 2026 desmou. The project's own source and documentation are licensed under the PolyForm Noncommercial License 1.0.0. SNESRecomp uses the same license, with additional permissions that require the software and the games built with it to stay free to download and play. Third-party components retain their own licenses. [Project license](LICENSE) · [Credits and component licenses](THIRD_PARTY.md)

Mega Man and Mega Man 7 are trademarks and copyrights of Capcom. This is an independent project unaffiliated with Capcom or Nintendo.
