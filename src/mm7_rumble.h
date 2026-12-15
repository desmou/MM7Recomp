#ifndef MM7_RUMBLE_H
#define MM7_RUMBLE_H

/* Mega Man 7 controller rumble.
 *
 * The SNES pad has no motor, so these are added effects, the same set and
 * strengths as Mega Man V's:
 *
 *   boss destroyed       strong, 1.2 s
 *   Mega Man destroyed   strong, 0.6 s
 *   Mega Man hit         medium, 0.15-0.25 s, scaled by the damage
 *   charged shot         light, 0.1 s
 *   boss hit             very light tap
 *   enemy destroyed      very light tap, at most one per 12 frames
 *
 * They are read from work RAM after each live frame: health, the boss bar
 * and the game's own sound requests (src/mm7_rumble_detect.c). The game
 * itself is unchanged.
 *
 * Switches, any one of which turns it off:
 *   - the Rumble entry on the launcher's Mods page;
 *   - [MegaMan7] Rumble = 0 in config.ini;
 *   - MM7_RUMBLE=0 in the environment (for this run only).
 *
 * MM7_RUMBLE_LOG=1 prints each event to stderr, to check it without a
 * controller in hand. */

#include <stddef.h>

struct SnesConfigBinding;
struct SnesDesktopHostFrameStats;
struct RecompLauncherCModProvider;

/* The [MegaMan7] config.ini keys this module owns. */
const struct SnesConfigBinding *Mm7RumbleConfigBindings(int *count);

/* SnesDesktopHostGame.after_run_frame */
void Mm7RumbleAfterRunFrame(const struct SnesDesktopHostFrameStats *stats);

/* SnesDesktopHostGame.mods_provider: the Rumble entry on the Mods page. */
const struct RecompLauncherCModProvider *Mm7RumbleModsProvider(void);

#endif /* MM7_RUMBLE_H */
