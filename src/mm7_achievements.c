#include "mm7_achievements.h"

#include "beam_frame_driver.h"

#ifdef MM7_ACHIEVEMENTS

#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"         /* g_ram, RtlStateGeneration */
#include "rl_achievements.h"

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

static int s_state;             /* 0 = not started, 1 = running, -1 = off */
static int s_load_pending;
static uint64_t s_generation;

/*
 * Console memory at the addresses achievement lists use for the SNES: work
 * RAM ($7E0000-$7FFFFF) from 0x000000. Mega Man 7 has no cartridge RAM, so
 * nothing lies above it.
 */
static uint32_t ReadRam(uint32_t address, uint8_t *buffer, uint32_t num_bytes, void *ud) {
  (void)ud;
  if (address >= sizeof(g_ram) || num_bytes > sizeof(g_ram) - address) return 0;
  memcpy(buffer, g_ram + address, num_bytes);
  return num_bytes;
}

static int Start(void) {
  const char *off = getenv("MM7_ACHIEVEMENTS");
  if (off && off[0] == '0') return -1;
  /* The catalog id is left empty: the launcher knows which game it started. */
  rl_ach_set_info("", SNES_GAME_VERSION);
  rl_ach_init("snes", ReadRam, NULL);
  /* s_generation stays 0 here, so a state loaded before the first frame
   * (the launcher's "continue from a save state") still counts as a load. */
  atexit(rl_ach_shutdown);
  return 1;
}

void Mm7AchievementsFrame(void) {
  if (s_state == 0) s_state = Start();
  if (s_state < 0) return;

  /*
   * A save state or a rewind puts the game somewhere the player did not play
   * to, so unlocks after it must not count as Ranked. Netplay rollback and
   * run-ahead also restore snapshots, many times a second; they leave
   * RtlStateGeneration() unchanged, which is how the two are told apart. A
   * reset changes the generation without a restore and is not a load.
   */
  const uint64_t generation = RtlStateGeneration();
  if (s_load_pending && generation != s_generation) {
    rl_ach_save_loaded();
    rl_ach_casual("save_state");
  }
  s_load_pending = 0;
  s_generation = generation;

  rl_ach_frame();
}

void Mm7AchievementsStateLoaded(uint32_t version) {
  snes_beam_frame_driver_state_loaded(version);
  s_load_pending = 1;
}

#else  /* !MM7_ACHIEVEMENTS */

void Mm7AchievementsFrame(void) {}

void Mm7AchievementsStateLoaded(uint32_t version) {
  snes_beam_frame_driver_state_loaded(version);
}

#endif
