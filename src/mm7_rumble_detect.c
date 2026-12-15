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
}

Mm7RumbleEvent Mm7RumbleCompare(const Mm7RumbleWatch *prev, const Mm7RumbleWatch *now) {
  Mm7RumbleEvent none = {kMm7RumbleNone, 0};
  if (!prev || !now || !prev->valid || !now->valid) return none;

  /* Mega Man first: his own hits matter more than the boss's. Both frames
   * must show the health bar, so a stage load or a menu reusing the player
   * object is never read as damage. */
  if (prev->health_bar == kMm7BarShown && now->health_bar == kMm7BarShown &&
      now->health < prev->health) {
    if (now->health == 0) return (Mm7RumbleEvent){kMm7RumbleDeath, prev->health};
    return (Mm7RumbleEvent){kMm7RumbleHurt, prev->health - now->health};
  }

  /* The boss bar, while it shows the same object on both frames. */
  if (prev->boss_bar == kMm7BarShown && now->boss_bar == kMm7BarShown &&
      prev->boss_object == now->boss_object && now->boss_health < prev->boss_health) {
    if (now->boss_health == 0) return (Mm7RumbleEvent){kMm7RumbleBossDefeated, prev->boss_health};
    return (Mm7RumbleEvent){kMm7RumbleBossHit, prev->boss_health - now->boss_health};
  }
  return none;
}

static uint16_t Motor(double level, int strength_percent) {
  if (strength_percent <= 0 || level <= 0) return 0;
  if (strength_percent > 100) strength_percent = 100;
  if (level > 1) level = 1;
  return (uint16_t)(level * strength_percent / 100.0 * 65535.0 + 0.5);
}

Mm7RumbleEffect Mm7RumbleEffectFor(Mm7RumbleEvent event, int strength_percent) {
  double low = 0, high = 0;
  uint32_t ms = 0;
  const int amount = event.amount > 28 ? 28 : event.amount;
  switch (event.kind) {
    case kMm7RumbleHurt:  /* most hits are 2-8; scale with the damage */
      low = 0.45 + 0.04 * amount;
      high = 0.30 + 0.04 * amount;
      ms = 140 + 12 * (uint32_t)amount;
      if (ms > 260) ms = 260;
      break;
    case kMm7RumbleDeath:
      low = 1.0; high = 0.8; ms = 650;
      break;
    case kMm7RumbleBossHit:  /* a tap on the light motor only */
      high = 0.30; ms = 70;
      break;
    case kMm7RumbleBossDefeated:
      low = 1.0; high = 1.0; ms = 1200;
      break;
    default:
      break;
  }
  Mm7RumbleEffect e = {Motor(low, strength_percent), Motor(high, strength_percent), ms};
  if (!e.low && !e.high) e.ms = 0;
  return e;
}
