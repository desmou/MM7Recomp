# Mega Man 7 Recomp v1.1.2 — Widescreen enemies and Recomp Achievements support

This release fixes enemies popping in at the old 4:3 edges in widescreen, prepares the game for Recomp Achievements in RecompLauncher, and brings the downloads in line with RecompLauncher's guide. With widescreen off, the game is unchanged from v1.1.0.

- **Widescreen enemies:** enemies in the side margins are now drawn. Before, an enemy that already existed there stayed invisible until it crossed the old 4:3 edge. Moving platforms and hazards now also appear beyond the wider view. `SNESRECOMP_WS_SPRITES=0` and `SNESRECOMP_WS_SPAWN_OBJECTS=0` turn the two changes off.
- **Widescreen shots:** Mega Man's shots and enemy shots now fly to the edge of the wider view. `SNESRECOMP_WS_SHOTS=0` turns this off.
- **Widescreen enemies that went missing:** some enemies remove themselves when they are off the original screen, and in wide views they could fail to appear at all. They now appear at the original distance.
- **Recomp Achievements:** the game can now report achievements to RecompLauncher. There is no achievement list for Mega Man 7 yet, so nothing unlocks until one is published. Loading a save state or rewinding makes later unlocks in that session Casual. Outside RecompLauncher this does nothing, and `MM7_ACHIEVEMENTS=0` turns it off.
- **Linux download:** now a `.tar.xz` of the same folder, replacing the `.zip`. This is the format RecompLauncher installs on Linux. Extract it with `tar -xf`.
- **Setup step:** if a RecompLauncher setup was cancelled while it prepared the build, the next run now starts that part again and no longer stops with an error.
- **README:** adds the "Get it on RecompLauncher" badge.

## Updating

In RecompLauncher, the update builds the game again from your ROM. If you set the game up yourself, download the new pack and run setup again to get the widescreen fixes.

## Known limitations

Some things still appear at the original 4:3 distance: enemies that remove themselves when off the original screen, enemies released by another object, and story characters and pickups. Achievements were tested with the library's test mode and a trial rule, not inside RecompLauncher. RecompLauncher setup has been tested by running its setup and start steps directly on Windows. The Linux download has been built but not run.
