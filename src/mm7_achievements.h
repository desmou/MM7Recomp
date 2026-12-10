#ifndef MM7_ACHIEVEMENTS_H
#define MM7_ACHIEVEMENTS_H

/*
 * Recomp Achievements (third_party/rl-achievements) for RecompLauncher.
 *
 * RecompLauncher sends a list of rules on console memory; the library checks
 * them once per frame and reports unlocks back to the launcher. Started any
 * other way the library does nothing. This file never writes guest memory,
 * so the game plays the same with it on or off.
 *
 * Off switch: set the environment variable MM7_ACHIEVEMENTS=0, or build with
 * -DMM7_ACHIEVEMENTS=OFF.
 */

#include <stdint.h>

/* Once per frame, after the guest frame has run. */
void Mm7AchievementsFrame(void);

/* From RtlGameInfo.on_state_loaded: a snapshot was restored. */
void Mm7AchievementsStateLoaded(uint32_t version);

#endif
