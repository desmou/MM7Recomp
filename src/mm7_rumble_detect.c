#include "mm7_rumble_detect.h"

#include <string.h>

static int Byte(const uint8_t *ram, size_t size, size_t address) {
  return address < size ? ram[address] : 0;
}

void Mm7RumbleRead(const uint8_t *ram, size_t ram_size, Mm7RumbleWatch *out) {
  memset(out, 0, sizeof(*out));
  if (!ram) return;
  out->valid = 1;
  out->health_bar = Byte(ram, ram_size, kMm7HealthBarState);
  out->health = Byte(ram, ram_size, kMm7PlayerHealth);
  out->boss_bar = Byte(ram, ram_size, kMm7BossBarState);
  if (out->boss_bar == kMm7BarShown) {
    out->boss_object = Byte(ram, ram_size, kMm7BossObject) |
                       Byte(ram, ram_size, kMm7BossObject + 1) << 8;
    out->boss_health = Byte(ram, ram_size, (size_t)out->boss_object + kMm7ObjectHealth) & 0x1F;
  }
  out->sound_write = Byte(ram, ram_size, kMm7SoundWrite) & kMm7SoundRingMask;
}

static Mm7RumbleEvent Stronger(Mm7RumbleEvent a, Mm7RumbleKind kind, int amount) {
  if (a.kind == kMm7RumbleNone || kind < a.kind) return (Mm7RumbleEvent){kind, amount};
  return a;
}

Mm7RumbleEvent Mm7RumbleCompare(const Mm7RumbleWatch *prev, const Mm7RumbleWatch *now,
                                const uint8_t *ram, size_t ram_size) {
  Mm7RumbleEvent e = {kMm7RumbleNone, 0};
  if (!prev || !now || !prev->valid || !now->valid) return e;

  /* Mega Man. Both frames must show the health bar, so a stage load or a
   * menu reusing the player object is never read as damage. */
  const int playing = prev->health_bar == kMm7BarShown && now->health_bar == kMm7BarShown;
  if (playing && now->health < prev->health) {
    if (now->health == 0) e = Stronger(e, kMm7RumbleDestroyed, prev->health);
    else e = Stronger(e, kMm7RumbleHit, prev->health - now->health);
  }

  /* The boss bar, while it shows the same object on both frames. */
  if (prev->boss_bar == kMm7BarShown && now->boss_bar == kMm7BarShown &&
      prev->boss_object == now->boss_object && now->boss_health < prev->boss_health) {
    if (now->boss_health == 0) e = Stronger(e, kMm7RumbleBossDestroyed, prev->boss_health);
    else e = Stronger(e, kMm7RumbleBossHit, prev->boss_health - now->boss_health);
  }

  /* The sounds requested since the last frame. The ring keeps 16; a frame
   * that asks for more than that loses the oldest, which only matters for
   * which tap plays. */
  if (playing && ram) {
    int charged = 0, charge_stop = 0, enemy = 0;
    for (int i = prev->sound_write; i != now->sound_write; i = (i + 2) & kMm7SoundRingMask) {
      const int sound = Byte(ram, ram_size, (size_t)kMm7SoundRing + (size_t)i);
      charged |= sound == kMm7SoundChargedShot;
      charge_stop |= sound == kMm7SoundChargeStop;
      enemy |= sound == kMm7SoundEnemyDestroyed;
    }
    if (charged && charge_stop) e = Stronger(e, kMm7RumbleChargedShot, 0);
    if (enemy) e = Stronger(e, kMm7RumbleEnemyDestroyed, 0);
  }
  return e;
}

int Mm7RumbleAllow(Mm7RumbleLimiter *limiter, Mm7RumbleKind kind, uint32_t frame) {
  if (kind != kMm7RumbleEnemyDestroyed) return kind != kMm7RumbleNone;
  if (limiter->tapped && frame - limiter->last_tap < kMm7EnemyTapFrames) return 0;
  limiter->tapped = 1;
  limiter->last_tap = frame;
  return 1;
}

static uint16_t Scale(uint32_t motor, int strength_percent) {
  const uint32_t v = (motor * (uint32_t)strength_percent + 50) / 100;
  return (uint16_t)(v > 0xFFFF ? 0xFFFF : v);
}

/* The table shared with Mega Man V (src/mmv_enhancements.c). */
Mm7RumbleEffect Mm7RumbleEffectFor(Mm7RumbleEvent event, int strength_percent) {
  Mm7RumbleEffect e = {0, 0, 0};
  int amount = event.amount < 1 ? 1 : event.amount > 8 ? 8 : event.amount;
  switch (event.kind) {
    case kMm7RumbleBossDestroyed:  e = (Mm7RumbleEffect){0xFFFF, 0xC000, 1200}; break;
    case kMm7RumbleDestroyed:      e = (Mm7RumbleEffect){0xFFFF, 0xA000, 600}; break;
    case kMm7RumbleHit:            /* 1 point -> 0x9000/0x5000 150 ms, 8+ -> 0xC000/0x8000 250 ms */
      e.low = (uint16_t)(0x9000 + (amount - 1) * (0xC000 - 0x9000) / 7);
      e.high = (uint16_t)(0x5000 + (amount - 1) * (0x8000 - 0x5000) / 7);
      e.ms = (uint32_t)(150 + (amount - 1) * 100 / 7);
      break;
    case kMm7RumbleChargedShot:    e = (Mm7RumbleEffect){0x2800, 0x7000, 100}; break;
    case kMm7RumbleBossHit:        e = (Mm7RumbleEffect){0x2000, 0x4800, 70}; break;
    case kMm7RumbleEnemyDestroyed: e = (Mm7RumbleEffect){0x1800, 0x3800, 70}; break;
    default: break;
  }
  if (strength_percent <= 0) return (Mm7RumbleEffect){0, 0, 0};
  e.low = Scale(e.low, strength_percent);
  e.high = Scale(e.high, strength_percent);
  if (!e.low && !e.high) e.ms = 0;
  return e;
}
