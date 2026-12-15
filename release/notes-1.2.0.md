# Mega Man 7 Recomp v1.2.0 — Controller rumble

This release adds controller rumble. The Super Nintendo had no rumble, so these effects are new, and the game itself is unchanged. They are the same as in Mega Man V Recomp.

- **Rumble:** a controller with motors rumbles during play:

  | Event | Rumble |
  | --- | --- |
  | Boss destroyed | Strong, 1.2 s |
  | Mega Man destroyed | Strong, 0.6 s |
  | Mega Man hit | Medium, 0.15–0.25 s, stronger for bigger hits |
  | Fully charged shot | Light, 0.1 s |
  | Boss hit | Very light tap |
  | Enemy destroyed | Very light tap, at most one every 12 frames |

  A stronger rumble is never cut short by a weaker one. Every connected controller rumbles.
- **Rumble settings:** rumble is on at Medium strength. The launcher's **Mods** page has a **Rumble** entry to turn it off or choose Low, Medium or High. The same settings are `Rumble` and `RumbleStrength` under `[MegaMan7]` in `build/config.ini`. `MM7_RUMBLE=0` turns it off for one run, and `MM7_RUMBLE_LOG=1` prints each effect to the console.
- **Release checks:** each release's downloads are now checked against what RecompLauncher and Quiver look for before anything is published.

## Updating

In RecompLauncher, the update builds the game again from your ROM. If you set the game up yourself, download the new pack and run setup again.

## Known limitations

Rumble has not yet been tried with a controller in hand, so the strengths may need tuning. Mega Man hit, Mega Man destroyed, the charged shot and destroyed enemies were checked in scripted runs of the intro stage. Boss hit and boss destroyed come from the game's boss health bar and have not been seen in a real boss fight. In widescreen, some things still appear at the original 4:3 distance, as in v1.1.2. The Linux download has been built but not run.
