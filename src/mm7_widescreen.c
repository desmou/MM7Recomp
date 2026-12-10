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

void Mm7WidescreenRegisterConfig(void) {
  ConfigSetBindings(kBindings, (int)(sizeof(kBindings) / sizeof(kBindings[0])));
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
 * side, and admits only class-3 enemy records. Controllers and everything
 * else still fire from the unmodified native pass, at the 4:3 anchor; enemies
 * this pass already created are flagged, so the native pass skips them.
 * An enemy destroyed while its record is still in the extra strip keeps its
 * record flagged until the strip moves off it, so the native pass cannot
 * pop it back in at x=288; this matches a kill in the original game.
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
 * Kill switches: SNESRECOMP_WS_SPAWN=0, SNESRECOMP_WS_CULL=0. */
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
  kMm7MaxTracked = 64,
};

static int s_cull_state;                /* 0 unchecked, 1 hooked, -1 refused */
static int s_cull_k;                    /* K for the hook; 0 = native test */
static int s_spawn_lead;                /* S for the hook; 0 = native only */
static int s_spawn_hooked;
static int s_env_spawn_off = -1, s_env_cull_off = -1;
static uint32_t s_frame_counter, s_last_hook_frame;
static int s_last_hook_step = -1;

typedef struct Mm7Tracked { uint16_t rec, x; uint8_t held; } Mm7Tracked;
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

static int Mm7InStrip(int x, int cam_x, int lead) {
  int lo, hi;
  Mm7NativeWindowX(cam_x, &lo, &hi);
  return (x >= lo - lead && x < lo) || (x >= hi && x < hi + lead);
}

static void Mm7Track(uint16_t rec, uint16_t x) {
  if (s_tracked_count < kMm7MaxTracked)
    s_tracked[s_tracked_count++] = (Mm7Tracked){rec, x, 0};
}

static void Mm7ReleaseAllHeld(void) {
  for (int i = 0; i < s_tracked_count; i++)
    if (s_tracked[i].held) g_ram[s_tracked[i].rec] = 0;
  s_tracked_count = 0;
}

/* Spawn one record exactly as $C1:35D7 does for a class-3 record. */
static void Mm7SpawnEnemyRecord(uint16_t rec) {
  if (g_ram[rec] != 0 || g_ram[rec + 1] != kMm7EnemyClass) return;
  for (uint32_t s = kMm7EnemyFirst; s < kMm7EnemyEnd; s += kMm7EnemyStride) {
    if (Rd16(s) != 0) continue;
    g_ram[rec] = 1;
    g_ram[s] = (uint8_t)(g_ram[s] + 1);
    g_ram[s + 0x0A] = g_ram[rec + 2];
    g_ram[s + 0x0B] = g_ram[rec + 3];
    Wr16(s + 0x05, Rd16(rec + 4));
    Wr16(s + 0x08, Rd16(rec + 6));
    Wr16(s + 0x0C, rec);
    Mm7Track(rec, (uint16_t)Rd16(rec + 4));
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

static void Mm7SpawnerHook(CpuState *cpu, uint32_t pc24) {
  (void)cpu; (void)pc24;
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

  /* Enemies we created: hold the record of one destroyed inside the strip;
   * release it once the strip has moved off it. */
  for (int i = 0; i < s_tracked_count;) {
    Mm7Tracked *t = &s_tracked[i];
    int in_strip = Mm7InStrip(t->x, cam_x, S);
    if (t->held) {
      if (!in_strip) {
        g_ram[t->rec] = 0;
        *t = s_tracked[--s_tracked_count];
        continue;
      }
    } else if (g_ram[t->rec] == 0) {
      if (in_strip) {
        g_ram[t->rec] = 1;
        t->held = 1;
      } else {
        *t = s_tracked[--s_tracked_count];
        continue;
      }
    }
    i++;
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

static void Mm7ApplyObjectWindows(int margin) {
  if (s_env_spawn_off < 0) {
    s_env_spawn_off = EnvOff("SNESRECOMP_WS_SPAWN");
    s_env_cull_off = EnvOff("SNESRECOMP_WS_CULL");
  }
  s_frame_counter++;
  const int lead = margin > 0 ? (margin + 31) & ~31 : 0;

  /* Spawn: dual pass through the hook. */
  const int S = s_env_spawn_off ? 0 : lead;
  if (S != s_spawn_lead) {
    if (S == 0) Mm7ReleaseAllHeld();
    s_last_hook_step = -1;
    s_spawn_lead = S;
  }
  if (S > 0 && !s_spawn_hooked) {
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
