#include "mm7_widescreen.h"
#include "mm7_background.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"          /* g_config, ConfigSetBindings */
#include "host_main.h"
#include "widescreen.h"      /* g_ws_active, g_ws_extra */
#include "widescreen_mod.h"
#include "common_rtl.h"         /* g_ram, g_ppu */
#include "common_cpu_infra.h"   /* g_snes */
#include "snes/metatile_background.h"
#include "cpu_state.h"
#include "snes/cart.h"
#include "snes/dma.h"
#include "snes/interp_bridge.h"
#include "snes/ppu.h"
#include "snes/snes.h"
#include "snes/ws_shadow.h"

/* Mega Man 7 stage background streams, measured from save-state dumps and
 * verified tile-for-tile against VRAM (0 mismatches over 896 tiles per layer
 * across a range of camera positions in the intro stage):
 *
 *   layout grid    32x32 screens, one byte (screen id) each:
 *                  BG1 $7E:2000, BG2 $7E:2400
 *   screen defs    $7E:2800 + id*0x200: 16x16 cells, 16-bit block id each
 *   block table    24-bit pointer at $7E:00E7 (e.g. $CB:8E00); 8 bytes per
 *                  16x16 block: TL, TR, BL, BR tilemap entries
 *   camera         BG1 X/Y $7E:1DDF/$7E:1DE1, BG2 X/Y $7E:1E2F/$7E:1E31
 *   tilemaps       BGnSC $51/$59, 64x32 at VRAM words $5000/$5800
 *
 * This is the same stream shape the engine's metatile helper decodes, so the
 * margins come from the game's own level data and are exact, including
 * columns the game has not streamed yet. The helper only engages when its
 * decode reproduces the native view, which also makes it the gameplay gate. */
static const SnesMetatileProfile kMm7BackgroundProfile = {
  .layers = {
    {.layoutBase = 0x2000, .screenDefs = 0x2800, .mtPtrAddr = 0x00E7,
     .worldXAddr = 0x1DDF, .worldYAddr = 0x1DE1, .bgsc = 0x51, .mapBaseWord = 0x5000},
    {.layoutBase = 0x2400, .screenDefs = 0x2800, .mtPtrAddr = 0x00E7,
     .worldXAddr = 0x1E2F, .worldYAddr = 0x1E31, .bgsc = 0x59, .mapBaseWord = 0x5800},
  },
  .layout_width_log2 = 5, .layout_height_log2 = 5,
  .screen_tiles_log2 = 5, .cell_tiles_log2 = 1,
  .modes = 1u << 1,
  .paired_faces = NULL,
};

enum { kMm7HudOamSlots = 24, kMm7HudBandLines = 112 };

/* Aspect and HUD choice; the on/off switch is the host's [Graphics]
 * Widescreen (g_config.widescreen). kMm7AspectUnset marks a config.ini this
 * game has never saved (no [MegaMan7] section); Mm7WidescreenAfterConfig
 * resolves it. */
enum { kMm7AspectUnset = -1 };
static int s_aspect = kMm7AspectUnset;
static int s_hud_anchored = 1;

static const SnesConfigBinding kBindings[] = {
  {"MegaMan7", "WidescreenAspect", SNES_CONFIG_INT, &s_aspect, 0, NULL, NULL},
  {"MegaMan7", "WidescreenHudAnchored", SNES_CONFIG_INT, &s_hud_anchored, 0, NULL, NULL},
};

const SnesConfigBinding *Mm7WidescreenConfigBindings(int *count) {
  *count = (int)(sizeof(kBindings) / sizeof(kBindings[0]));
  return kBindings;
}

static void ws_get(void *ctx, SnesWidescreenSettings *out) {
  (void)ctx;
  out->enabled = g_config.widescreen ? 1 : 0;
  out->aspect = s_aspect;
  out->hud_anchored = s_hud_anchored;
}

static int ws_apply(void *ctx, const SnesWidescreenSettings *s) {
  (void)ctx;
  g_config.widescreen = s->enabled != 0;
  s_aspect = (s->aspect >= SNES_WIDESCREEN_FIT && s->aspect <= SNES_WIDESCREEN_32_9)
      ? s->aspect : SNES_WIDESCREEN_FIT;
  s_hud_anchored = s->hud_anchored != 0;
  return 1;
}

static int ws_save(void *ctx) {
  (void)ctx;
  /* Writes config.ini, including the [MegaMan7] bindings above. */
  snesrecomp_desktop_set_widescreen(g_config.widescreen);
  return 1;
}

static const SnesWidescreenMod kMod = {
  .package_id = "megaman7.widescreen",
  .feature_id = "widescreen",
  .context = NULL,
  .hud_option = 1,
  .get = ws_get,
  .apply = ws_apply,
  .save = ws_save,
  .last_error = NULL,
};

const struct SnesWidescreenMod *Mm7WidescreenMod(void) { return &kMod; }

void Mm7WidescreenAfterConfig(void) {
  /* The host's first-run config.ini says Widescreen = 1 for every
   * native-widescreen title, so the key alone cannot tell a player's choice
   * from that template. A file without our [MegaMan7] settings has never
   * been saved by this game: start it at 4:3. Saving from the launcher
   * writes the section, and from then on the player's setting stands. */
  if (!ConfigHasWidescreen() || s_aspect == kMm7AspectUnset)
    g_config.widescreen = false;
  if (s_aspect == kMm7AspectUnset) s_aspect = SNES_WIDESCREEN_FIT;
}

void Mm7WidescreenPrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h) {
  SnesWidescreenSettings s;
  ws_get(NULL, &s);
  *frame_h = 224;
  *frame_w = SnesWidescreenFrameWidth(&s, drawable_w, drawable_h, 256, 224,
                                      256 + 2 * kPpuMaxFrameExtra);
  /* SNESRECOMP_WS_EXTRA=<px> pins the per-side margin for probes and CI
   * (engine contract, ppu.h); it only applies while widescreen is enabled. */
  int pinned = PpuWsExtraOverride();
  if (s.enabled && pinned >= 0) *frame_w = 256 + 2 * pinned;
}

/* Object windows ----------------------------------------------------------
 *
 * Mega Man 7 creates objects from per-stage spawn records and deletes enemies
 * when they leave a window around the camera. Both windows are sized for the
 * 256-pixel view, so in widescreen enemies would pop in and vanish inside the
 * visible margins.
 *
 * Records live in WRAM bank $7E, 8 bytes each:
 *   +0 spawned flag  +1 class  +2 type  +3 subtype  +4 X  +6 Y
 * Class picks the slot pool ($C1:080B): 0 -> $16C0, 1 -> $10C0,
 * 2 -> $1E60 (16-byte stage controllers: camera locks, section logic),
 * 3 -> $19C0..$1DC0 (64-byte enemies). $F000 + 2*col gives each 32px
 * column's record range; $F300/$F200 list the records of each 32px row.
 *
 * Spawner $C1:34AC, called once per gameplay frame: when the camera
 * ($1DC5/$1DC8) crosses a 32px step against last frame's ($1DDF/$1DE1), it
 * spawns the column at step+$120 (right) or step-$20 (left), filtered to
 * Y in [stepY-$20, +$140); then the row at stepY+$100 (down) or stepY-$20
 * (up), filtered to X in [step-$20, +$160). Native window: [step-32, step+320).
 *
 * Widening (P9/P10 in snesrecomp's docs/WIDESCREEN_PATTERNS.md): a
 * pre-opcode hook at $C1:34AC runs a second pass first, mirroring the same
 * events over the extra strip of S px (margin rounded up to 32) on each
 * side, and admits the records of visible objects: class 3 (enemies) and
 * class 0 (platforms, blocks, hazards). Class 1 holds scripted actors (the
 * opening stage's cutscene actor, type $16, is removed by the previous
 * scene's cleanup if it exists early and the cutscene then never starts),
 * so it stays at the 4:3 anchor with the class-2 controllers, which
 * still fire from the unmodified native pass; objects
 * this pass already created are flagged, so the native pass skips them.
 * An object that is destroyed, or leaves, inside the visible view while its
 * record is still outside the native window keeps its record flagged until
 * the record is well inside that window, past the column the native pass
 * spawns. The native pass therefore cannot bring it back at x=288, which
 * matches a kill in the original game. One that disappears outside the view
 * (it wandered off and was culled) is released instead, so the native pass
 * creates it at the 4:3 anchor as the original game does; scripted enemies
 * such as the opening stage's mid-boss depend on that.
 *
 * Some objects delete themselves when they start outside the 4:3 window,
 * with a test of their own that the despawn hook below does not reach. One
 * that is gone within a few frames of an early spawn is handed back to the
 * native pass, and its type is left to the native pass from then on: it
 * appears at the 4:3 anchor, exactly as in the original game.
 *
 * Despawn: $C1:00F0 is the off-screen test objects run before JSL $C108DE
 * (delete), with D = the object: offscreen = (x - camX + $48) >= $190. A
 * pre-opcode hook on its CMP ($C1:00FC, A = x - camX + $48) widens the X
 * window by K = S + 32 per side, past the spawn strip so a fresh spawn is
 * never culled on the next frame (P7): (A + K) >= $190 + 2K. The cartridge
 * image is not modified.
 *
 * Only the visible object pools are widened ($0C00..$1DC0: player shots,
 * effects, projectiles, enemies). The class-2 stage controllers at $1E60+
 * keep the 4:3 test: the game ends scripted scenes by letting a controller
 * fall behind the camera and be deleted, and another controller waits for
 * that. Kept alive by a wider window, the controller left behind after the
 * opening Dr. Light scene never went away, so the scripted run that follows
 * never ended and the player never got control (margins over ~130px).
 *
 * Kill switches: SNESRECOMP_WS_SPAWN=0 (all early spawning),
 * SNESRECOMP_WS_SPAWN_OBJECTS=0 (class 0 only), SNESRECOMP_WS_CULL=0.
 * SNESRECOMP_WS_OBJLOG=<file> logs every object created or removed in the
 * three pools, for checking the above; it changes nothing. */
enum {
  kMm7CullCmpPc = 0xC100FC,          /* CMP #$0190 in the off-screen test */
  kMm7CullSpan = 0x0190,
  kMm7ObjectsFirst = 0x0C00,         /* first visible object pool */
};
/* ADC #$0048 / CMP #$0190 at $C1:00F9, verified before hooking. */
static const uint8_t kMm7CullCode[] = {0x69, 0x48, 0x00, 0xC9, 0x90, 0x01};

enum {
  kMm7SpawnerPc = 0xC134AC,
  kMm7CamX = 0x1DC5, kMm7CamY = 0x1DC8,
  kMm7PrevCamX = 0x1DDF, kMm7PrevCamY = 0x1DE1,
  kMm7EnemyFirst = 0x19C0, kMm7EnemyEnd = 0x1DC0, kMm7EnemyStride = 0x40,
  kMm7EnemyClass = 3,
  kMm7MaxTracked = 96,
  kMm7SelfCullFrames = 8,   /* gone this soon after an early spawn: its own test */
};

/* Slot pools by record class, as $C1:080B picks them. Class 2 (stage
 * controllers, $1E60) is never spawned early. */
typedef struct Mm7Pool { uint16_t first, end, stride; } Mm7Pool;
static const Mm7Pool kMm7Pools[4] = {
  {0x16C0, 0x19C0, 0x30},
  {0x10C0, 0x15C0, 0x20},
  {0, 0, 0},
  {0x19C0, 0x1DC0, 0x40},
};

static int s_cull_state;                /* 0 unchecked, 1 hooked, -1 refused */
static int s_cull_k;                    /* K for the hook; 0 = native test */
static int s_spawn_lead;                /* S for the hook; 0 = native only */
static int s_spawn_hooked;
static int s_env_spawn_off = -1, s_env_cull_off = -1, s_env_objects_off;
static uint8_t s_native_only[4][256];   /* [class][type]: left to the native pass */
static FILE *s_objlog;
static uint32_t s_frame_counter, s_last_hook_frame;
static int s_last_hook_step = -1;

typedef struct Mm7Tracked {
  uint16_t rec, x, slot;
  int16_t last_sx, last_sy; /* where it last was on screen, while alive */
  uint32_t born;            /* s_frame_counter at our spawn */
  uint8_t held, cls, type;
} Mm7Tracked;
static int s_view_margin;   /* visible pixels beside the 4:3 picture */
static Mm7Tracked s_tracked[kMm7MaxTracked];
static int s_tracked_count;

static const uint8_t *Mm7RomBytes(uint32_t addr24, uint32_t count) {
  /* HiROM: banks $C0-$FF map the image linearly. */
  if (!g_snes || !g_snes->cart || !g_snes->cart->rom) return NULL;
  uint32_t off = addr24 & 0x3FFFFF;
  if (off + count > g_snes->cart->romImageSize) return NULL;
  return &g_snes->cart->rom[off];
}

/* Runs before CMP #$0190 with A = x - camX + $48 and D = the object. For a
 * widened object, replace A by a value that makes the unmodified CMP give the
 * widened answer; A is dead after the compare on both paths. */
static void Mm7CullHook(CpuState *cpu, uint32_t pc24) {
  (void)pc24;
  const int K = s_cull_k;
  if (K <= 0) return;
  if (cpu->D < kMm7ObjectsFirst || cpu->D >= kMm7EnemyEnd) return;
  const uint16_t biased = (uint16_t)(cpu->A + K);
  cpu->A = biased >= (uint16_t)(kMm7CullSpan + 2 * K) ? 0xFFFF : 0x0000;
}

static int EnvOff(const char *name) {
  const char *e = getenv(name);
  return e && e[0] == '0';
}

static inline int Rd16(uint32_t a) { return g_ram[a] | (g_ram[a + 1] << 8); }
static inline void Wr16(uint32_t a, int v) {
  g_ram[a] = (uint8_t)v;
  g_ram[a + 1] = (uint8_t)(v >> 8);
}

/* Native X window for the current camera step: [lo, hi). */
static void Mm7NativeWindowX(int cam_x, int *lo, int *hi) {
  int step = cam_x & ~31;
  *lo = step - 32;
  *hi = step + 320;
}

static void Mm7Track(uint16_t rec, uint16_t x, uint16_t slot) {
  if (s_tracked_count < kMm7MaxTracked)
    s_tracked[s_tracked_count++] = (Mm7Tracked){
        rec, x, slot, 0x7FFF, 0x7FFF, s_frame_counter, 0, g_ram[rec + 1], g_ram[rec + 2]};
}

static void Mm7ReleaseAllHeld(void) {
  for (int i = 0; i < s_tracked_count; i++)
    if (s_tracked[i].held) g_ram[s_tracked[i].rec] = 0;
  s_tracked_count = 0;
}

/* Spawn one record exactly as $C1:35D7 does: the same slot search for its
 * class and the same fields, which are common to all classes. */
static void Mm7SpawnEnemyRecord(uint16_t rec) {
  const int cls = g_ram[rec + 1];
  if (g_ram[rec] != 0 || (cls != kMm7EnemyClass && cls != 0)) return;
  if (cls != kMm7EnemyClass && s_env_objects_off) return;
  if (s_native_only[cls][g_ram[rec + 2]]) return;
  const Mm7Pool *pool = &kMm7Pools[cls];
  for (uint32_t s = pool->first; s < pool->end; s += pool->stride) {
    if (Rd16(s) != 0) continue;
    g_ram[rec] = 1;
    g_ram[s] = (uint8_t)(g_ram[s] + 1);
    g_ram[s + 0x0A] = g_ram[rec + 2];
    g_ram[s + 0x0B] = g_ram[rec + 3];
    Wr16(s + 0x05, Rd16(rec + 4));
    Wr16(s + 0x08, Rd16(rec + 6));
    Wr16(s + 0x0C, rec);
    Mm7Track(rec, (uint16_t)Rd16(rec + 4), (uint16_t)s);
    return;
  }
}

/* Records of the 32px column starting at col_x, Y-filtered like the
 * native column pass. */
static void Mm7SpawnColumn(int col_x, int cam_y) {
  if (col_x < 0 || (col_x & 0xE000)) return;
  int ylo = cam_y - 32, yspan = 0x120;
  if (ylo < 0) { ylo = 0; yspan = 0x100; }
  ylo &= ~31;
  uint32_t idx = 0xF000 + ((uint32_t)col_x >> 4);
  int rec = Rd16(idx), end = Rd16(idx + 2);
  for (int guard = 0; rec != end && guard < 256; rec += 8, guard++) {
    if (rec < 0x2000 || rec > 0xFFF8) return;
    int d = Rd16(rec + 6) - ylo;
    if (d >= 0 && (d & ~31) <= yspan) Mm7SpawnEnemyRecord((uint16_t)rec);
  }
}

/* Records of the 32px row starting at row_y whose X lies in the extra
 * strips beside the native row range. */
static void Mm7SpawnRowStrips(int row_y, int cam_x, int lead) {
  if (row_y < 0 || (row_y & 0xE000)) return;
  int base = cam_x - 32, span = 0x160;
  if (base < 0) { base = 0; span = 0x140; }
  base &= ~31;
  uint32_t r = 0xF300 + ((uint32_t)row_y >> 5);
  int first = g_ram[r], count = (g_ram[r + 1] - first) & 0xFF;
  for (int i = 0; i < count; i++) {
    int rec = (Rd16(0xF200 + 2 * (first + i)) + 0xF500) & 0xFFFF;
    if (rec < 0x2000 || rec > 0xFFF8) continue;
    int x = Rd16(rec + 4);
    if ((x >= base - lead && x < base) || (x >= base + span && x < base + span + lead))
      Mm7SpawnEnemyRecord((uint16_t)rec);
  }
}

/* SNESRECOMP_WS_OBJLOG: one line per object created or removed, in screen
 * coordinates, with the record it came from (0 or stale for an object another
 * object created). Reads memory only. */
static void Mm7ObjectLog(void) {
  static uint8_t alive[4][64];
  const int cam_x = Rd16(kMm7CamX), cam_y = Rd16(kMm7CamY);
  for (int cls = 0; cls < 4; cls++) {
    const Mm7Pool *pool = &kMm7Pools[cls];
    if (!pool->stride) continue;
    int n = 0;
    for (uint32_t s = pool->first; s < pool->end && n < 64; s += pool->stride, n++) {
      const int now = Rd16(s) != 0;
      if (now == alive[cls][n]) continue;
      alive[cls][n] = (uint8_t)now;
      const int rec = Rd16(s + 0x0C);
      const int from_rec = now && rec >= 0xF500 && g_ram[rec + 1] == cls &&
                           g_ram[rec + 2] == g_ram[s + 0x0A];
      fprintf(s_objlog, "%u %c c%d s%04x t%02x.%02x x%d y%d cam%d,%d rec%04x%s\n",
              (unsigned)s_frame_counter, now ? '+' : '-', cls, (unsigned)s,
              g_ram[s + 0x0A], g_ram[s + 0x0B], (int16_t)(Rd16(s + 0x05) - cam_x),
              (int16_t)(Rd16(s + 0x08) - cam_y), cam_x, cam_y, from_rec ? rec : 0,
              now ? "" : " gone");
    }
  }
}

/* SNESRECOMP_WS_OBJLOG: who deletes an object ($C1:08DE), by return address. */
static void Mm7DeleteLogHook(CpuState *cpu, uint32_t pc24) {
  (void)pc24;
  if (!s_objlog || cpu->D < 0x10C0 || cpu->D >= kMm7EnemyEnd) return;
  const uint32_t sp = cpu->S;
  fprintf(s_objlog, "%u del s%04x t%02x.%02x x%d from %02X:%04X\n", (unsigned)s_frame_counter,
          (unsigned)cpu->D, g_ram[cpu->D + 0x0A], g_ram[cpu->D + 0x0B],
          (int16_t)(Rd16(cpu->D + 0x05) - Rd16(kMm7CamX)),
          g_ram[(sp + 3) & 0xFFFF], (unsigned)Rd16((sp + 1) & 0xFFFF));
}

static void Mm7SpawnerHook(CpuState *cpu, uint32_t pc24) {
  (void)cpu; (void)pc24;
  if (s_objlog) Mm7ObjectLog();
  const int S = s_spawn_lead;
  if (S <= 0) return;
  const int cam_x = Rd16(kMm7CamX), cam_y = Rd16(kMm7CamY);
  const int prev_x = Rd16(kMm7PrevCamX), prev_y = Rd16(kMm7PrevCamY);
  const int step = cam_x & ~31;

  /* A gap in calls (menu, boss intro, stage load) or a camera jump means the
   * record table may have been rebuilt: forget what we spawned and fill the
   * strips afresh, as the game itself does when it repopulates. */
  int fresh = s_last_hook_step < 0 || s_frame_counter - s_last_hook_frame > 2 ||
              abs(step - s_last_hook_step) > 64;
  s_last_hook_frame = s_frame_counter;
  s_last_hook_step = step;
  if (fresh) {
    s_tracked_count = 0;   /* table may be new: do not touch its flags */
    int lo, hi;
    Mm7NativeWindowX(cam_x, &lo, &hi);
    for (int c = lo - S; c < lo; c += 32) Mm7SpawnColumn(c, cam_y);
    for (int c = hi; c < hi + S; c += 32) Mm7SpawnColumn(c, cam_y);
    return;
  }

  /* Objects we created, until their record is inside the native window. */
  int lo, hi;
  Mm7NativeWindowX(cam_x, &lo, &hi);
  for (int i = 0; i < s_tracked_count;) {
    Mm7Tracked *t = &s_tracked[i];
    const int alive = Rd16(t->slot) != 0 && Rd16(t->slot + 0x0C) == t->rec;
    /* Outside the native window, or in the column at its edge that the
     * native pass spawns as the camera reaches it. */
    const int pending = t->x >= hi - 32 || t->x < lo + 32;
    const int far_away = t->x >= hi + S + 64 || t->x < lo - S - 64;
    if (alive) {
      t->last_sx = (int16_t)(Rd16(t->slot + 0x05) - cam_x);
      t->last_sy = (int16_t)(Rd16(t->slot + 0x08) - cam_y);
      if (!pending) { *t = s_tracked[--s_tracked_count]; continue; }
      i++;
      continue;
    }
    if (t->held) {
      if (!pending || far_away) {
        g_ram[t->rec] = 0;
        *t = s_tracked[--s_tracked_count];
        continue;
      }
      i++;
      continue;
    }
    if (pending && !far_away && s_frame_counter - t->born <= kMm7SelfCullFrames) {
      /* Gone almost at once, by its own off-screen test: give the record
       * back to the native pass and stop spawning this type early. */
      s_native_only[t->cls][t->type] = 1;
      g_ram[t->rec] = 0;
      if (s_objlog)
        fprintf(s_objlog, "native-only class %d type %02x (rec %04x)\n", t->cls, t->type, t->rec);
    } else if (pending && !far_away && g_ram[t->rec] == 0 &&
               t->last_sx >= -s_view_margin && t->last_sx < 256 + s_view_margin &&
               t->last_sy >= 0 && t->last_sy < 224) {
      /* Seen to go: hold its record so it does not come back at the anchor. */
      g_ram[t->rec] = 1;
      t->held = 1;
      i++;
      continue;
    }
    *t = s_tracked[--s_tracked_count];
  }

  if ((step) != (prev_x & ~31)) {
    /* The column the strip's outer edge just reached, per direction. */
    if (prev_x < cam_x) Mm7SpawnColumn(step + 0x120 + S, cam_y);
    else Mm7SpawnColumn(step - 0x20 - S, cam_y);
  }
  if ((cam_y & ~31) != (prev_y & ~31)) {
    int row = prev_y < cam_y ? (cam_y & ~31) + 0x100 : (cam_y & ~31) - 0x20;
    Mm7SpawnRowStrips(row, cam_x, S);
  }
}

/* Sprites in the margins ----------------------------------------------------
 *
 * The game refuses to draw an object beyond the 4:3 picture in two places, so
 * without this an enemy that already exists in a margin stays invisible until
 * it crosses the old screen edge.
 *
 * 1. Visibility ($C0:3C72, $C0:3C9E, $C0:3CC4): an object is queued for
 *    drawing only if x - camX + bias < span, with three bias/span pairs
 *    ($80/$200, $20/$140, $40/$180). Hooks on the three CMPs widen each
 *    window by the margin per side: (A + M) >= span + 2M. The same test
 *    sets the object's on-screen flag ($0E = $81), which game logic reads
 *    (the opening cutscene waits for the truck's flag to clear, and some
 *    enemies remove themselves on it), so an object admitted only by the
 *    widening is queued for drawing with the flag left at 0, as the
 *    original test would leave it: a hook on the STX $0E at $C0:3CE7.
 * 2. The OAM emitter ($C0:3EE0, four flip variants): each sprite piece is
 *    dropped unless x + 16 < $10F, one unsigned compare. Hooks on the four
 *    CMPs accept x in [-16 - M, 255 + M) (P8 in WIDESCREEN_PATTERNS.md).
 *
 * OAM holds nine bits of X, which cannot place a sprite uniquely once the
 * picture is wider than 512 columns. The emitter's own 16-bit X is therefore
 * kept per OAM slot as $C0:4106 writes it (slot = $DC, X = $04) and handed to
 * the PPU when that slot's XY word is uploaded from the buffer at $0700.
 * Nothing here writes guest memory; only the compares' outcomes change.
 *
 * Kill switch: SNESRECOMP_WS_SPRITES=0. */
enum {
  kMm7OamWritePc = 0xC04106,
  kMm7OamBuffer = 0x0700,
  kMm7OamSlotAddr = 0x00DC,
  kMm7PieceXAddr = 0x0004,
  kMm7PieceSpan = 0x010F,
  kMm7VisibleFlagPc = 0xC03CE7,
};
static const uint32_t kMm7PieceCmpPc[4] = {0xC03F6B, 0xC03FDF, 0xC0404D, 0xC040C7};
static const struct { uint32_t pc; uint16_t span; } kMm7VisibleCmp[3] = {
  {0xC03C7F, 0x0200}, {0xC03CAB, 0x0140}, {0xC03CD1, 0x0180},
};
static int s_sprite_state;              /* 0 unchecked, 1 hooked, -1 refused */
static int s_sprite_m;                  /* margin for the hooks; 0 = native */
static int s_env_sprites_off;
static int s_margin_only_d = -1;      /* object admitted by the widening only */
static int16_t s_oam_full_x[128];
static uint8_t s_oam_full_x_set[128];

static void Mm7VisibleHook(CpuState *cpu, uint32_t pc24) {
  const int M = s_sprite_m;
  if (M <= 0) return;
  for (int i = 0; i < 3; i++) {
    if (kMm7VisibleCmp[i].pc != pc24) continue;
    const uint16_t native = cpu->A;
    const uint16_t biased = (uint16_t)(native + M);
    const int reject = biased >= (uint16_t)(kMm7VisibleCmp[i].span + 2 * M);
    s_margin_only_d = (!reject && native >= kMm7VisibleCmp[i].span) ? cpu->D : -1;
    cpu->A = reject ? 0xFFFF : 0x0000;
    return;
  }
}

/* X = $81 on entry, about to become the object's on-screen flag. */
static void Mm7VisibleFlagHook(CpuState *cpu, uint32_t pc24) {
  (void)pc24;
  if (s_margin_only_d == (int)cpu->D) cpu->X = 0;
  s_margin_only_d = -1;
}

/* The player's shots ($C1:5017) live while (x - camX) & $FF00 == 0, that
 * is, inside the 256 columns of the 4:3 picture, and are removed at its
 * edges. A hook on the AND at $C1:5027 extends that to the whole view for
 * the objects between the player and the spawned pools ($0C40-$10BF).
 * Kill switch: SNESRECOMP_WS_SHOTS=0. */
enum { kMm7ShotAndPc = 0xC15027 };
static int s_shot_m;

static void Mm7ShotHook(CpuState *cpu, uint32_t pc24) {
  (void)pc24;
  const int M = s_shot_m;
  if (M <= 0 || cpu->D < 0x0C40 || cpu->D >= 0x10C0) return;
  const int v = (int16_t)cpu->A;
  cpu->A = (v >= -M && v < 256 + M) ? 0x0000 : 0xFF00;
}

/* A = piece x + 16 on entry; dead after the compare on both paths. */
static void Mm7PieceHook(CpuState *cpu, uint32_t pc24) {
  (void)pc24;
  const int M = s_sprite_m;
  if (M <= 0) return;
  const int v = (int16_t)cpu->A;
  cpu->A = (v >= -M && v < kMm7PieceSpan + M) ? 0x0000 : 0xFFFF;
}

static void Mm7OamWriteHook(CpuState *cpu, uint32_t pc24) {
  (void)cpu; (void)pc24;
  const unsigned slot = g_ram[kMm7OamSlotAddr];
  if (slot >= 128) return;
  s_oam_full_x[slot] = (int16_t)Rd16(kMm7PieceXAddr);
  s_oam_full_x_set[slot] = 1;
}

static void Mm7OamUploadHook(uint8_t bank, uint16_t y_addr, uint8_t slot) {
  if (s_sprite_m <= 0 || !g_ppu || slot >= 128 || !s_oam_full_x_set[slot]) return;
  if ((bank != 0x00 && bank != 0x7E) || y_addr != kMm7OamBuffer + 4 * slot + 1) return;
  PpuWsSetOamFullX(g_ppu, slot, s_oam_full_x[slot]);
}

static int Mm7CmpImmAt(uint32_t pc24, uint16_t value) {
  const uint8_t *code = Mm7RomBytes(pc24, 3);
  return code && code[0] == 0xC9 && code[1] == (value & 0xFF) && code[2] == (value >> 8);
}

static void Mm7ApplySpriteWindows(int margin) {
  if (s_sprite_state == 0) {
    s_env_sprites_off = EnvOff("SNESRECOMP_WS_SPRITES");
    int ok = !s_env_sprites_off;
    for (int i = 0; ok && i < 4; i++) ok = Mm7CmpImmAt(kMm7PieceCmpPc[i], kMm7PieceSpan);
    for (int i = 0; ok && i < 3; i++) ok = Mm7CmpImmAt(kMm7VisibleCmp[i].pc, kMm7VisibleCmp[i].span);
    if (ok) { const uint8_t *c = Mm7RomBytes(kMm7VisibleFlagPc - 2, 4);
      ok = c && c[0] == 0xA2 && c[1] == 0x81 && c[2] == 0x86 && c[3] == 0x0E; }
    if (ok) {
      for (int i = 0; ok && i < 4; i++)
        ok = interp_bridge_add_pre_opcode_hook(kMm7PieceCmpPc[i], Mm7PieceHook) != 0;
      for (int i = 0; ok && i < 3; i++)
        ok = interp_bridge_add_pre_opcode_hook(kMm7VisibleCmp[i].pc, Mm7VisibleHook) != 0;
      ok = ok && interp_bridge_add_pre_opcode_hook(kMm7OamWritePc, Mm7OamWriteHook) != 0;
      ok = ok && interp_bridge_add_pre_opcode_hook(kMm7VisibleFlagPc, Mm7VisibleFlagHook) != 0;
      if (ok) dma_set_oam_xy_notify_hook(Mm7OamUploadHook);
    }
    if (!ok && !s_env_sprites_off)
      fprintf(stderr, "[mm7-ws] sprite drawing code not as expected; "
                      "sprites stay inside the 4:3 picture\n");
    s_sprite_state = ok ? 1 : -1;
  }
  s_sprite_m = s_sprite_state > 0 ? margin : 0;
  static int s_shot_state;
  if (s_shot_state == 0) {
    const uint8_t *c = Mm7RomBytes(kMm7ShotAndPc, 3);
    s_shot_state = (!EnvOff("SNESRECOMP_WS_SHOTS") && c && c[0] == 0x29 && c[1] == 0x00 &&
                    c[2] == 0xFF && interp_bridge_add_pre_opcode_hook(kMm7ShotAndPc, Mm7ShotHook) != 0)
                       ? 1 : -1;
  }
  s_shot_m = s_shot_state > 0 ? s_sprite_m : 0;
  if (g_ppu) PpuWsEnableOamFullX(g_ppu, s_sprite_m > 0);
}

static void Mm7ApplyObjectWindows(int margin) {
  if (margin > 0 || s_sprite_state != 0) Mm7ApplySpriteWindows(margin);
  if (s_env_spawn_off < 0) {
    s_env_spawn_off = EnvOff("SNESRECOMP_WS_SPAWN");
    s_env_cull_off = EnvOff("SNESRECOMP_WS_CULL");
    s_env_objects_off = EnvOff("SNESRECOMP_WS_SPAWN_OBJECTS");
    const char *log = getenv("SNESRECOMP_WS_OBJLOG");
    if (log && log[0]) s_objlog = fopen(log, "w");
    if (s_objlog) interp_bridge_add_pre_opcode_hook(0xC108DE, Mm7DeleteLogHook);
  }
  s_frame_counter++;
  s_view_margin = margin;
  const int lead = margin > 0 ? (margin + 31) & ~31 : 0;

  /* Spawn: dual pass through the hook. */
  const int S = s_env_spawn_off ? 0 : lead;
  if (S != s_spawn_lead) {
    if (S == 0) Mm7ReleaseAllHeld();
    s_last_hook_step = -1;
    s_spawn_lead = S;
  }
  if ((S > 0 || s_objlog) && !s_spawn_hooked) {
    s_spawn_hooked = interp_bridge_add_pre_opcode_hook(kMm7SpawnerPc, Mm7SpawnerHook) ? 1 : -1;
    if (s_spawn_hooked < 0)
      fprintf(stderr, "[mm7-ws] could not hook the spawner; widescreen spawning disabled\n");
  }

  /* Despawn: hook on the off-screen test's compare. */
  const int K = (s_env_cull_off || !lead) ? 0 : lead + 32;
  if (K > 0 && s_cull_state == 0) {
    const uint8_t *code = Mm7RomBytes(kMm7CullCmpPc - 3, sizeof(kMm7CullCode));
    if (!code || memcmp(code, kMm7CullCode, sizeof(kMm7CullCode)) != 0) {
      fprintf(stderr, "[mm7-ws] off-screen test at $%06X not as expected; "
                      "widescreen despawn widening disabled\n",
              (unsigned)kMm7CullCmpPc);
      s_cull_state = -1;
    } else if (!interp_bridge_add_pre_opcode_hook(kMm7CullCmpPc, Mm7CullHook)) {
      fprintf(stderr, "[mm7-ws] could not hook the off-screen test; "
                      "widescreen despawn widening disabled\n");
      s_cull_state = -1;
    } else {
      s_cull_state = 1;
    }
  }
  s_cull_k = s_cull_state > 0 ? K : 0;
}

/* Room edges ---------------------------------------------------------------
 *
 * Stage layouts hold one byte per 256x256 screen; id 0 marks a cell with no
 * screen in it (the defs it would index are some other screen's data). At a
 * room wall the native view never shows such a cell, but the margins do.
 * Following P2b in snesrecomp's docs/WIDESCREEN_PATTERNS.md, the authored
 * canvas comes from the loaded layout: where a margin would reach an empty
 * cell, the layer reflects about that wall, and objects beyond it are
 * clipped. A layer whose native screen is itself empty shows nothing in the
 * margins. Kill switch: SNESRECOMP_WS_ROOM_EDGES=0. */
static int Mm7WorldScroll(int layer, int *wx, int *wy) {
  const SnesMetatileStream *st = &kMm7BackgroundProfile.layers[layer];
  /* Same alignment as the margin provider: 64x32 maps alias every 512/256. */
  int x = Rd16(st->worldXAddr), y = Rd16(st->worldYAddr);
  int dx = (g_ppu->hScroll[layer] - x) & 511, dy = (g_ppu->vScroll[layer] - y) & 255;
  if (dx >= 256) dx -= 512;
  if (dy >= 128) dy -= 256;
  *wx = x + dx;
  *wy = y + dy;
  return *wx >= 0 && *wy >= 0;
}

static int Mm7LayoutCell(int layer, int row, int col) {
  if (row < 0 || row > 31 || col < 0 || col > 31) return 0;
  return g_ram[kMm7BackgroundProfile.layers[layer].layoutBase + row * 32 + col];
}

static void Mm7ApplyRoomEdges(void) {
  static int off = -1;
  if (off < 0) off = EnvOff("SNESRECOMP_WS_ROOM_EDGES");
  const int extra = g_ws_extra;
  if (off || extra <= 0) return;
  for (int layer = 0; layer < 2; layer++) {
    int wx, wy;
    if (!Mm7WorldScroll(layer, &wx, &wy)) continue;
    const int hs = g_ppu->hScroll[layer];
    const int c0 = wx >> 8, c1 = (wx + 255) >> 8;
    int slot = 0;
    for (int row = wy >> 8; row <= (wy + 223) >> 8 && slot < kPpuWsWorldBands; row++, slot++) {
      int y0 = row * 256 - wy, y1 = (row + 1) * 256 - wy;
      if (y0 < 0) y0 = 0;
      if (y1 > 224) y1 = 224;
      if (y1 <= y0) continue;
      const int void_left = !Mm7LayoutCell(layer, row, c0);
      const int void_right = !Mm7LayoutCell(layer, row, c1);
      int L = c0, R = c1;
      if (void_left || void_right) {
        /* The native view itself reaches an empty cell on this side (the
         * game shows nothing there either): keep that margin empty. Native
         * columns are never clipped, so a bound at the native edge clips the
         * whole margin; the other side is bounded by its own room edge. */
        while (!void_right && R < 31 && (R + 1) * 256 < wx + 256 + extra &&
               Mm7LayoutCell(layer, row, R + 1)) R++;
        while (!void_left && L > 0 && L * 256 > wx - extra &&
               Mm7LayoutCell(layer, row, L - 1)) L--;
        int left = void_left ? hs : hs + (L * 256 - wx);
        int right = void_right ? hs + 256 : hs + ((R + 1) * 256 - wx);
        if (!void_left && L * 256 <= wx - extra) left = hs < extra ? -1 : 0;
        if (!void_right && (R + 1) * 256 >= wx + 256 + extra) right = 0xFFFF;
        if (left < 0) continue;
        PpuSetWidescreenLayerWorldClipBandSlot(g_ppu, (uint8_t)slot, (uint8_t)layer,
            (uint8_t)y0, (uint8_t)y1, (uint8_t)layer, (uint16_t)left, (uint16_t)right);
        continue;
      }
      while (L > 0 && L * 256 > wx - extra && Mm7LayoutCell(layer, row, L - 1)) L--;
      while (R < 31 && (R + 1) * 256 < wx + 256 + extra && Mm7LayoutCell(layer, row, R + 1)) R++;
      const int left_world = L * 256, right_world = (R + 1) * 256;
      const int need_left = left_world > wx - extra;
      const int need_right = right_world < wx + 256 + extra;
      if (!need_left && !need_right) continue;
      /* Bounds are in the PPU's own scroll space (10-bit hScroll). */
      int left = need_left ? hs + (left_world - wx) : 0;
      int right = need_right ? hs + (right_world - wx) : 0xFFFF;
      /* An unneeded left bound of 0 must still sit beyond the margin, and a
       * needed one cannot go below 0; skip the frame's band if either fails. */
      if (left < 0 || (!need_left && hs < extra)) continue;
      PpuSetWidescreenLayerWorldMirrorBandSlot(g_ppu, (uint8_t)slot, (uint8_t)layer,
          (uint8_t)y0, (uint8_t)y1, (uint16_t)left, (uint16_t)right);
      if (layer == 0)   /* objects past BG1's walls, measured against BG1 */
        PpuSetWidescreenLayerWorldClipBandSlot(g_ppu, (uint8_t)slot, 4,
            (uint8_t)y0, (uint8_t)y1, 0, (uint16_t)left, (uint16_t)right);
    }
  }
}

/* HUD anchoring workaround. In Turbo Man's stage (stage id 4 at $0B73) the
 * renderer draws the anchored life bar a second time at its native position,
 * although OAM holds it once (slots 0-7, one OAM upload per frame, no OAM
 * priority rotation; confirmed with the OBJ layer isolated). The cause is in
 * the engine renderer and is reported upstream; until it is fixed, that stage
 * keeps the HUD at its native position. Kill switch for the workaround:
 * SNESRECOMP_WS_HUD_STAGE_GUARD=0. */
enum { kMm7StageIdAddr = 0x0B73, kMm7StageTurboMan = 4 };

static int Mm7HudAnchorUnsafe(void) {
  static int guard = -1;
  if (guard < 0) guard = !EnvOff("SNESRECOMP_WS_HUD_STAGE_GUARD");
  return guard && g_ram[kMm7StageIdAddr] == kMm7StageTurboMan;
}

void Mm7WidescreenApplyFramePolicy(void) {
  /* Object windows follow the configured margin rather than the per-frame
   * gate: the guest decides spawns before we know which screen it draws. */
  Mm7ApplyObjectWindows(g_ws_active ? g_ws_extra : 0);
  if (!g_ws_active || !g_ppu || !g_snes) return;
  Mm7BackgroundConfigureMargins(g_snes, g_ppu, g_ram, &kMm7BackgroundProfile);
  /* Gate: show margins only where the stage stream proves itself against
   * the native picture. Title, menus, stage select and any screen this
   * profile does not describe stay pillarboxed at the authentic 4:3. */
  if (!WsShadowLayerActive(0)) {
    PpuSetExtraSideSpace(g_ppu, 0, 0, 0);
    return;
  }
  PpuSetExtraSideSpace(g_ppu, g_ws_extra, g_ws_extra, 0);
  Mm7ApplyRoomEdges();
  /* HUD: OAM slots 0-23 are the game's fixed HUD reserve (life bar in 0-7;
   * 8-23 stay parked until weapon/boss bars need them); gameplay objects
   * start at slot 24. Every HUD element hugs a screen edge, so the left half
   * rides the left margin and the right half the right margin. */
  /* The PPU keeps the HUD band between frames, so turning anchoring off (the
   * setting, or the stage guard) must clear it rather than just not set it. */
  if (s_hud_anchored && !Mm7HudAnchorUnsafe()) {
    PpuSetWsHudOamBand(g_ppu, kMm7HudBandLines, 128, 129);
    PpuSetWsHudOamShiftRange(g_ppu, 0, kMm7HudOamSlots);
  } else {
    PpuSetWsHudOamBand(g_ppu, 0, 0, 0);
    PpuSetWsHudOamShiftRange(g_ppu, 0, 0);
  }
}
