#include "mm7_rumble.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"          /* g_ram, RtlStateGeneration */
#include "config.h"              /* SnesConfigBinding, WriteConfigFile */
#include "host_api.h"            /* snesrecomp_host_frame_is_live */
#include "host_main.h"
#include "mm7_rumble_detect.h"
#include "settings_mod.h"

/* ── Settings ──────────────────────────────────────────────────────────── */

/* Percent of the shared table (src/mm7_rumble_detect.c): Medium is the
 * table itself, the same as Mega Man V. */
enum { kStrengthLow = 60, kStrengthMedium = 100, kStrengthHigh = 130 };

static int s_enabled = 1;
static int s_strength = kStrengthMedium;

static const struct SnesConfigBinding kBindings[] = {
  {"MegaMan7", "Rumble", SNES_CONFIG_INT, &s_enabled, 0, NULL, NULL},
  {"MegaMan7", "RumbleStrength", SNES_CONFIG_INT, &s_strength, 0, NULL, NULL},
};

const struct SnesConfigBinding *Mm7RumbleConfigBindings(int *count) {
  *count = (int)(sizeof(kBindings) / sizeof(kBindings[0]));
  return kBindings;
}

/* MM7_RUMBLE_LOG=1 prints each event to stderr, with how many controllers
 * it went to. With rumble off it prints what would have played, so a test
 * run can check the events without shaking anything. */
static int EnvLog(void) {
  static int on = -1;
  if (on < 0) {
    const char *e = getenv("MM7_RUMBLE_LOG");
    on = e && e[0] == '1';
  }
  return on;
}

static int EnvOff(void) {
  static int off = -1;
  if (off < 0) {
    const char *e = getenv("MM7_RUMBLE");
    off = e && e[0] == '0';
  }
  return off;
}

/* Snapped to one of the three choices, whatever config.ini holds. */
static int Strength(void) {
  if (s_strength < (kStrengthLow + kStrengthMedium) / 2) return kStrengthLow;
  if (s_strength > (kStrengthMedium + kStrengthHigh) / 2) return kStrengthHigh;
  return kStrengthMedium;
}

/* ── Output ────────────────────────────────────────────────────────────── */

/* Every open controller rumbles. Mega Man 7 is a one-player game, and the
 * host keeps its seat-to-device table to itself. */
static int Send(uint16_t low, uint16_t high, uint32_t ms) {
  int sent = 0;
#if SNESRECOMP_SDL3
  int n = 0;
  SDL_JoystickID *ids = SDL_GetJoysticks(&n);
  for (int i = 0; ids && i < n; ++i) {
    SDL_Joystick *j = SDL_GetJoystickFromID(ids[i]);
    if (j && SDL_RumbleJoystick(j, low, high, ms)) ++sent;
  }
  SDL_free(ids);
#else
  const int n = SDL_NumJoysticks();
  for (int i = 0; i < n; ++i) {
    SDL_Joystick *j = SDL_JoystickFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
    if (j && SDL_JoystickRumble(j, low, high, ms) == 0) ++sent;
  }
#endif
  return sent;
}

static uint64_t NowMs(void) {
#if SNESRECOMP_SDL3
  return SDL_GetTicks();
#else
  return SDL_GetTicks64();
#endif
}

static uint64_t s_busy_until;   /* the running effect ends here */
static uint32_t s_busy_level;   /* and is this strong (low + high) */

static const char *const kNames[kMm7RumbleKindCount] = {
  "none", "boss-destroyed", "destroyed", "hit", "charged-shot", "boss-hit", "enemy-destroyed",
};

static unsigned s_frame;

static void Play(Mm7RumbleEvent event, Mm7RumbleEffect e) {
  if (!e.ms) return;
  const uint64_t now = NowMs();
  const uint32_t level = (uint32_t)e.low + e.high;
  /* A weaker effect never cuts a stronger one short: an enemy tap during a
   * hit does not end the hit's rumble. */
  if (now < s_busy_until && level < s_busy_level) {
    if (EnvLog()) fprintf(stderr, "[rumble] %s %d: under a stronger effect, skipped\n",
                          kNames[event.kind], event.amount);
    return;
  }
  const int sent = Send(e.low, e.high, e.ms);
  if (EnvLog())
    fprintf(stderr, "[rumble] frame %u %s %d: low=%u high=%u %ums, %d controller(s)\n",
            s_frame, kNames[event.kind], event.amount, e.low, e.high, (unsigned)e.ms, sent);
  s_busy_until = now + e.ms;
  s_busy_level = level;
}

static void Stop(void) {
  if (NowMs() < s_busy_until) Send(0, 0, 0);
  s_busy_until = 0;
  s_busy_level = 0;
}

/* ── Per frame ─────────────────────────────────────────────────────────── */

static Mm7RumbleWatch s_prev;
static uint64_t s_generation;
static Mm7RumbleLimiter s_limiter;

void Mm7RumbleAfterRunFrame(const struct SnesDesktopHostFrameStats *stats) {
  s_frame = stats ? (unsigned)stats->frame : 0;
  /* Run-ahead and netplay rollback re-run frames the player already felt. */
  if (!snesrecomp_host_frame_is_live()) return;

  Mm7RumbleWatch now;
  Mm7RumbleRead(g_ram, sizeof(g_ram), &now);

  /* A save state, rewind or reset jumps somewhere else: compare from the
   * new place, and stop whatever was still running. */
  const uint64_t generation = RtlStateGeneration();
  if (generation != s_generation) {
    s_generation = generation;
    s_prev = now;
    Stop();
    return;
  }

  const Mm7RumbleEvent event = Mm7RumbleCompare(&s_prev, &now, g_ram, sizeof(g_ram));
  s_prev = now;
  if (!Mm7RumbleAllow(&s_limiter, event.kind, s_frame)) return;
  const Mm7RumbleEffect effect = Mm7RumbleEffectFor(event, Strength());
  if (s_enabled && !EnvOff()) {
    Play(event, effect);
  } else if (EnvLog()) {  /* what would have played: MM7_RUMBLE=0 MM7_RUMBLE_LOG=1 */
    fprintf(stderr, "[rumble] frame %u %s %d: low=%u high=%u %ums (off)\n", s_frame,
            kNames[event.kind], event.amount, effect.low, effect.high, (unsigned)effect.ms);
  }
}

/* ── Mods page ─────────────────────────────────────────────────────────── */

static const SnesSettingChoice kStrengthChoices[] = {
  {"Low", "Low"}, {"Medium", "Medium"}, {"High", "High"},
};
static const SnesSettingOption kOptions[] = {
  {"strength", "Strength", "How hard the controller shakes.", "Medium",
   kStrengthChoices, 3},
};
static const SnesSettingFeature kFeatures[] = {
  {"megaman7.rumble", "rumble", "Rumble", "1.0",
   "Shakes the controller when a boss is destroyed, when Mega Man is "
   "destroyed or hit (harder for bigger hits), when he fires a fully charged "
   "shot, and with a light tap when a boss is hit or an enemy is destroyed. "
   "Every connected controller that has motors rumbles.",
   kOptions, 1, "Controls"},
};

static int mod_enabled(void *ctx, int feature) {
  (void)ctx; (void)feature;
  return s_enabled != 0;
}

static int mod_enable(void *ctx, int feature, int on) {
  (void)ctx; (void)feature;
  s_enabled = on != 0;
  if (!s_enabled) Stop();
  return 1;
}

static int mod_read(void *ctx, int feature, const char *option, char *value, size_t capacity) {
  (void)ctx; (void)feature;
  if (strcmp(option, "strength") != 0 || capacity < 8) return 0;
  const int s = Strength();
  strcpy(value, s == kStrengthLow ? "Low" : s == kStrengthHigh ? "High" : "Medium");
  return 1;
}

static int mod_write(void *ctx, int feature, const char *option, const char *value) {
  (void)ctx; (void)feature;
  if (strcmp(option, "strength") != 0) return 0;
  if (!strcmp(value, "Low")) s_strength = kStrengthLow;
  else if (!strcmp(value, "High")) s_strength = kStrengthHigh;
  else s_strength = kStrengthMedium;
  return 1;
}

static int mod_save(void *ctx) {
  (void)ctx;
  WriteConfigFile(snesrecomp_desktop_config_path());
  return 1;
}

static SnesSettingsMod s_mod = {
  .features = kFeatures,
  .feature_count = 1,
  .author = "desmou",
  .enabled = mod_enabled,
  .enable = mod_enable,
  .read = mod_read,
  .write = mod_write,
  .save = mod_save,
};

const struct RecompLauncherCModProvider *Mm7RumbleModsProvider(void) {
  return SnesSettingsModProvider(&s_mod);
}
