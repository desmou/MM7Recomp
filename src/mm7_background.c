/* Mega Man 7 background margins: level-data provider for ws_shadow.
 *
 * Adapted from snesrecomp's runner/src/snes/metatile_background.c (the
 * metatile provider written for Mega Man X2/X3), trimmed to the paths this
 * game uses. The one functional difference is the uninitialised-pointer
 * guard: the engine copy rejects block-table pointers below $8000, which is
 * right for LoROM titles but rejects four of Mega Man 7's eight robot master
 * stages, whose HiROM tables live in the low half of bank $CC (e.g.
 * $CC:1198). Here the guard requires a HiROM ROM bank and a non-null
 * pointer instead. If the engine adopts an equivalent guard, this file can
 * go back to SnesMetatileConfigureMargins. */
#include "mm7_background.h"

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "snes/cart.h"
#include "snes/ppu.h"
#include "snes/snes.h"
#include "snes/ws_shadow.h"

static const SnesMetatileProfile *s_profile;
static Snes *s_snes;
static Ppu *s_ppu;
static uint8_t *s_ram;
/* A frame-local memo avoids decoding the same metatile on all eight raster
 * lines; collisions simply re-resolve. */
static uint32_t s_tile_keys[4096];
static uint16_t s_tile_values[4096];

static uint16_t wram16(uint32_t addr) {
  return (uint16_t)(s_ram[addr] | (s_ram[addr + 1] << 8));
}

/* Exact tilemap entry for world pixel (px, py), via the game's own walk:
 * layout byte -> screen definition -> block index -> block table. */
static uint16_t world_tile(const SnesMetatileStream *s, uint32_t px, uint32_t py) {
  unsigned screen_shift = s_profile->screen_tiles_log2;
  unsigned cell_shift = s_profile->cell_tiles_log2;
  unsigned screen_pixels = screen_shift + 3;
  unsigned cell_pixels = cell_shift + 3;
  unsigned layout_mask_x = (1u << s_profile->layout_width_log2) - 1;
  unsigned layout_mask_y = (1u << s_profile->layout_height_log2) - 1;
  uint32_t li = (((py >> screen_pixels) & layout_mask_y) << s_profile->layout_width_log2) |
                ((px >> screen_pixels) & layout_mask_x);
  uint8_t sid = s_ram[s->layoutBase + li];
  unsigned cells_log2 = screen_shift - cell_shift;
  unsigned cells_mask = (1u << cells_log2) - 1;
  uint32_t cell = (((py >> cell_pixels) & cells_mask) << cells_log2) |
                  ((px >> cell_pixels) & cells_mask);
  uint16_t ba = (uint16_t)(s->screenDefs + ((uint32_t)sid << (cells_log2 * 2 + 1)) + cell * 2);
  uint16_t block = (uint16_t)(s_ram[ba] | (s_ram[(uint16_t)(ba + 1)] << 8));
  uint16_t mt_addr = wram16(s->mtPtrAddr);
  uint8_t mt_bank = s_ram[s->mtPtrAddr + 2];
  unsigned tile_mask = (1u << cell_shift) - 1;
  unsigned sub = (((py >> 3) & tile_mask) << cell_shift) | ((px >> 3) & tile_mask);
  uint16_t a = (uint16_t)(mt_addr + ((uint32_t)block << (cell_shift * 2 + 1)) + sub * 2);
  return (uint16_t)(cart_read(s_snes->cart, mt_bank, a) |
                    (cart_read(s_snes->cart, mt_bank, (uint16_t)(a + 1)) << 8));
}

static uint16_t source_tile(const SnesMetatileStream *stream, uint32_t tx, uint32_t ty) {
  uint32_t key = tx | (ty << 10) | ((uint32_t)(stream == &s_profile->layers[1]) << 20);
  unsigned cache = (key * 2654435761u) >> 20;
  if (s_tile_keys[cache] == key + 1) return s_tile_values[cache];
  uint16_t entry = world_tile(stream, tx * 8, ty * 8);
  s_tile_keys[cache] = key + 1;
  s_tile_values[cache] = entry;
  return entry;
}

/* VRAM word address the 64x32 map stores world pixel (px, py) at. */
static uint16_t vram_word(const SnesMetatileStream *s, uint32_t px, uint32_t py) {
  uint32_t tx = px >> 3, ty = py >> 3;
  return (uint16_t)(s->mapBaseWord + ((tx >> 5) & 1u) * 0x400u +
                    (ty & 0x1F) * 0x20u + (tx & 0x1F));
}

/* The resolver must reproduce the live native view to earn the margins. */
static bool stream_valid(const SnesMetatileStream *s, int32_t wx, int32_t wy) {
  if (wx < 0 || wy < 0) return false;
  /* Boot/menu frames can show the gameplay BG setup while the block-table
   * pointer is still unset: require a HiROM ROM bank and a non-null pointer. */
  uint8_t bank = s_ram[s->mtPtrAddr + 2];
  if (bank < 0xC0 || (wram16(s->mtPtrAddr) == 0 && bank == 0xC0)) return false;
  int miss = 0, modal = 0;
  uint16_t modal_tile = 0;
  uint16_t got_v[12];
  for (int i = 0; i < 12; i++) {
    uint32_t px = (uint32_t)wx + 10u + (uint32_t)i * 20u;        /* 10..230 */
    uint32_t py = (uint32_t)wy + 12u + (uint32_t)(i % 6) * 36u;  /* 12..192 */
    uint16_t want = world_tile(s, px, py);
    uint16_t got = s_ppu->vram[vram_word(s, px, py) & 0x7FFF];
    got_v[i] = got;
    if (want != got) miss++;
  }
  /* One mismatch tolerated: an in-flight column upload must not flicker the
   * margins off for a frame. Two or more: not our scene. */
  if (miss > 1) return false;
  /* BG1 is the terrain stream; an empty native window is still terrain. */
  if (s == &s_profile->layers[0]) return true;
  /* BG2: a near-uniform sample proves nothing (a mostly transparent object
   * layer matches blank level data trivially). Require positive evidence. */
  for (int i = 0; i < 12; i++) {
    int same = 0;
    for (int j = 0; j < 12; j++) same += (got_v[j] == got_v[i]);
    if (same > modal) {
      modal = same;
      modal_tile = got_v[i];
    }
  }
  if (modal <= 9) return true;
  int proof = 0, proof_miss = 0;
  for (uint32_t y = 4; y < 224; y += 8) {
    for (uint32_t x = 4; x < 256; x += 8) {
      uint32_t px = (uint32_t)wx + x, py = (uint32_t)wy + y;
      uint16_t want = world_tile(s, px, py);
      if (want == modal_tile) continue;
      uint16_t got = s_ppu->vram[vram_word(s, px, py) & 0x7FFF];
      if (want == got) {
        if (++proof >= 6) return true;
      } else if (++proof_miss > 1) {
        return false;
      }
    }
  }
  return false;
}

/* Whole-view audit. The 12-point sample above tolerates a single miss so an
 * in-flight column upload cannot flicker the margins, but some screens (Turbo
 * Man's factory) rewrite large parts of their tilemap at run time, so the
 * level data no longer describes what the game draws and the margins would
 * show the unrewritten blocks as junk. Count mismatches over the whole native
 * view; more than one 16px column upload's worth (2 x 28 tiles) means the
 * level data is not this screen's picture. */
enum { kAuditMaxMiss = 64 };

static bool stream_matches_view(const SnesMetatileStream *s, int32_t wx, int32_t wy) {
  int miss = 0;
  for (uint32_t y = 4; y < 224; y += 8) {
    for (uint32_t x = 4; x < 256; x += 8) {
      uint32_t px = (uint32_t)wx + x, py = (uint32_t)wy + y;
      if (source_tile(s, px >> 3, py >> 3) != s_ppu->vram[vram_word(s, px, py) & 0x7FFF] &&
          ++miss > kAuditMaxMiss)
        return false;
    }
  }
  return true;
}

static WsShadowSource world_provider(void *context, uint32_t tx, uint32_t ty,
                                     uint16_t *entry) {
  const SnesMetatileStream *stream = context;
  unsigned world_w = 1u << (s_profile->layout_width_log2 + s_profile->screen_tiles_log2);
  unsigned world_h = 1u << (s_profile->layout_height_log2 + s_profile->screen_tiles_log2);
  if (tx >= world_w || ty >= world_h) return kWsShadowMiss;
  *entry = source_tile(stream, tx, ty);
  return kWsShadowExact;
}

void Mm7BackgroundConfigureMargins(Snes *snes, Ppu *ppu, uint8_t *ram,
                                   const SnesMetatileProfile *profile) {
  if (!snes || !ppu || !ram || !profile) return;
  s_profile = profile;
  s_snes = snes;
  s_ppu = ppu;
  s_ram = ram;
  static int on = -1;
  if (on < 0) {
    const char *e = getenv("SNESRECOMP_WS_BG_MARGINS");
    on = !e || e[0] != '0';
  }
  unsigned mode = ppu->bgmode & 0x37;
  bool scene = on && mode < 8 && (profile->modes & (1u << mode)) &&
               ppu->bgXsc[0] == profile->layers[0].bgsc &&
               ppu->bgXsc[1] == profile->layers[1].bgsc;
  bool any = false;
  memset(s_tile_keys, 0, sizeof(s_tile_keys));
  static int audit_on = -1;
  if (audit_on < 0) {
    const char *e = getenv("SNESRECOMP_WS_BG_AUDIT");
    audit_on = !e || e[0] != '0';
  }
  /* Either layer failing the whole-view audit keeps the screen at 4:3: a
   * margin with only one layer filled would expose the other's stale VRAM. */
  if (scene && audit_on) for (unsigned layer = 0; layer < 2 && scene; ++layer) {
    const SnesMetatileStream *stream = &profile->layers[layer];
    int32_t wx = wram16(stream->worldXAddr), wy = wram16(stream->worldYAddr);
    int32_t dx = (ppu->hScroll[layer] - wx) & 511, dy = (ppu->vScroll[layer] - wy) & 255;
    if (dx >= 256) dx -= 512;
    if (dy >= 128) dy -= 256;
    wx += dx;
    wy += dy;
    if (wx < 0 || wy < 0) continue;
    if (stream_valid(stream, wx, wy) && !stream_matches_view(stream, wx, wy)) scene = false;
  }
  if (scene) for (unsigned layer = 0; layer < 2; ++layer) {
    const SnesMetatileStream *stream = &profile->layers[layer];
    int32_t wx = wram16(stream->worldXAddr), wy = wram16(stream->worldYAddr);
    /* 64x32 maps alias every 512/256 px; align the WRAM camera to the
     * scroll the PPU actually uses. */
    int32_t dx = (ppu->hScroll[layer] - wx) & 511, dy = (ppu->vScroll[layer] - wy) & 255;
    if (dx >= 256) dx -= 512;
    if (dy >= 128) dy -= 256;
    wx += dx;
    wy += dy;
    if (!stream_valid(stream, wx, wy)) continue;
    WsShadowSetWorld(layer, (uint32_t)wx, (uint32_t)wy);
    WsShadowSetScroll(layer, ppu->hScroll[layer], ppu->vScroll[layer]);
    WsShadowSetWorldProvider(layer, world_provider, (void *)stream, layer == 0);
    WsShadowSetBlankTile(layer, -1);
    WsShadowSetRespectGameWrites(layer, 60);
    any = true;
  }
  static bool was_active;
  if (!any && was_active) WsShadowReset();
  was_active = any;
  WsShadowFrame(ppu);
}
