# Mega Man 7 Recomp v1.1.0 — experimental widescreen

This release adds optional **widescreen** to the Mega Man 7 recompilation and
moves the project onto the current SNESRecomp engine.

> You need your own Mega Man 7 (USA) ROM. These downloads contain no game
> data: on first launch the launcher asks for your ROM, checks it, generates
> the native code on your computer and builds it. This takes a few minutes
> the first time.

## Downloads

| Platform | File |
|---|---|
| Windows x64 | `mega-man-7-1.1.0-windows-x64.zip` |
| Linux x64 | `mega-man-7-1.1.0-linux-x64.zip` |

macOS builds will follow once they have been tested on a Mac.

Checksums are in `SHA256SUMS`. Unzip, run `MegaMan7SNESRecomp`, and follow
the first-run steps. Expected ROM: `Mega Man 7 (USA).sfc`, CRC32 `2d947536`.

## Widescreen (experimental)

Widescreen is off by default. Enable **Widescreen** on the launcher's
**Mods** page, then choose an aspect ratio: Fit to screen, 16:9, 21:9 or 32:9.

- The extra view is filled from each stage's own level data, so you see what
  is really to the left and right. Room walls stay walls: the margin never
  shows into the next room.
- The life, weapon and boss bars move to the screen edges (switch to
  *HUD anchoring: Center* to keep them in place).
- Enemies appear and disappear beyond the wider view instead of popping in
  inside it.
- Title, menus, stage select, some transitions, and screens that redraw
  their own tilemap stay 4:3 with black side bars.
- With widescreen off, the picture is identical to the original
  recompilation.

### Tested

At 16:9 unless noted:

- A new game from power-on: the title, both opening scenes and the opening
  stage up to the mid-boss, at 16:9, 21:9, 32:9 and an in-between "Fit to
  screen" width.
- All eight robot master stages from the start (also at 32:9) and from each
  checkpoint, and every robot master boss fight reached that way.
- The Wily fortress stages from their start, including a Bass fight and a
  rematch.

Not yet tested: the Robot Museum, the final Wily fights, the ending, the
weapon energy bar, and a full playthrough.

### Known limitations

- **Turbo Man's stage** is mostly shown at 4:3, because the stage redraws its
  own background and the margins can't be filled reliably. Its life bar stays
  at the native position there, which avoids an engine bug that could draw
  the bar twice.
- Wider views keep more enemies alive at once. At 32:9 the stage openings
  used up to 12 of the game's 16 enemy slots. In a crowded room the game may skip
  spawning an extra enemy.

Please report problems on the issue tracker with the stage, the aspect ratio
and a screenshot.

## Other changes

- Rebuilt on the current SNESRecomp engine and recomp-ui launcher, with
  setup-pack releases for Windows and Linux.

## Credits

Original Mega Man 7 Recomp by omegakatana92. SNESRecomp and recomp-ui by
Matthew Stanley and RetroPortingToolKit. Mega Man and Mega Man 7 are
trademarks and copyrights of Capcom; this project is not affiliated with or
endorsed by Capcom. Free to download and play, under the PolyForm
Noncommercial License 1.0.0.

## Build details

Expected ROM SHA-256: `a255fec32453739903a1954149f19bc9658f4a415600b44badf1d4e5e13a16f9`.
The portable build tools (cmake-clang-v1) are embedded in every pack, so the
first run downloads nothing.

```
Framework revisions in this build:
  snesrecomp=af3c34538dcd59c0c690fac1a7f97945c1d7915a  (af3c34538dcd)
  recomp-ui=ff93c64ddd80b6461544878b3628d5f84f8c2f70  (ff93c64ddd80)
  recomp-net=7a4d330ecf995b881d167234da3c0b01675fd512  (7a4d330ecf99)
  retcomm-rbengine=2a03e73693acee0fb78076ea058642c931bef12e  (2a03e73693ac)
```
