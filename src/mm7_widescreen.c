#include "mm7_widescreen.h"

#include <stdio.h>
#include <string.h>

#include "config.h"          /* g_config, ConfigSetBindings */
#include "host_main.h"
#include "widescreen.h"      /* g_ws_active, g_ws_extra */
#include "widescreen_mod.h"
#include "common_rtl.h"         /* g_ram, g_ppu */
#include "common_cpu_infra.h"   /* g_snes */
#include "snes/metatile_background.h"
#include "snes/ppu.h"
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
 * Widescreen (g_config.widescreen). */
static int s_aspect = SNES_WIDESCREEN_FIT;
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

void Mm7WidescreenPrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h) {
  SnesWidescreenSettings s;
  ws_get(NULL, &s);
  *frame_h = 224;
  *frame_w = SnesWidescreenFrameWidth(&s, drawable_w, drawable_h, 256, 224,
                                      256 + 2 * kPpuMaxFrameExtra);
}

void Mm7WidescreenApplyFramePolicy(void) {
  if (!g_ws_active || !g_ppu || !g_snes) return;
  SnesMetatileConfigureMargins(g_snes, g_ppu, g_ram, &kMm7BackgroundProfile,
                               true, 0, false);
  /* Gate: show margins only where the stage stream proves itself against
   * the native picture. Title, menus, stage select and any screen this
   * profile does not describe stay pillarboxed at the authentic 4:3. */
  if (!WsShadowLayerActive(0)) {
    PpuSetExtraSideSpace(g_ppu, 0, 0, 0);
    return;
  }
  PpuSetExtraSideSpace(g_ppu, g_ws_extra, g_ws_extra, 0);
  /* HUD: OAM slots 0-23 are the game's fixed HUD reserve (life bar in 0-7;
   * 8-23 stay parked until weapon/boss bars need them); gameplay objects
   * start at slot 24. Every HUD element hugs a screen edge, so the left half
   * rides the left margin and the right half the right margin. */
  if (s_hud_anchored) {
    PpuSetWsHudOamBand(g_ppu, kMm7HudBandLines, 128, 129);
    PpuSetWsHudOamShiftRange(g_ppu, 0, kMm7HudOamSlots);
  }
}
