# Mega Man 7 Recomp v1.1.2 — Recomp Achievements support

This release prepares the game for Recomp Achievements in RecompLauncher and brings the downloads in line with RecompLauncher's guide. Gameplay is unchanged from v1.1.0.

- **Recomp Achievements:** the game can now report achievements to RecompLauncher. There is no achievement list for Mega Man 7 yet, so nothing unlocks until one is published. Loading a save state or rewinding makes later unlocks in that session Casual. Outside RecompLauncher this does nothing, and `MM7_ACHIEVEMENTS=0` turns it off.
- **Linux download:** now a `.tar.xz` of the same folder, replacing the `.zip`. This is the format RecompLauncher installs on Linux. Extract it with `tar -xf`.
- **Setup step:** if a RecompLauncher setup was cancelled while it prepared the build, the next run now starts that part again and no longer stops with an error.
- **README:** adds the "Get it on RecompLauncher" badge.

## Updating

In RecompLauncher, the update builds the game again from your ROM. If you set the game up yourself and do not use RecompLauncher, v1.1.1 plays the same.

## Known limitations

Achievements were tested with the library's test mode and a trial rule, not inside RecompLauncher. RecompLauncher setup has been tested by running its setup and start steps directly on Windows. The Linux download has been built but not run.
