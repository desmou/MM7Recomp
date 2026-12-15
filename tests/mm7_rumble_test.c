/* Rumble event detection on made-up work RAM. No ROM and no SDL.
 * Built and run by CTest when MM7_TESTS is on:
 *   cmake -B build -DMM7_TESTS=ON && cmake --build build --target mm7_rumble_test
 *   ctest --test-dir build -R mm7_rumble */

#include <stdio.h>
#include <string.h>

#include "mm7_rumble_detect.h"

static uint8_t ram[0x20000];
static int failures;

#define CHECK(cond) do { if (!(cond)) { \
  fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
  ++failures; } } while (0)

static void Stage(int health) {
  memset(ram, 0, sizeof(ram));
  ram[kMm7HealthBarState] = kMm7BarShown;
  ram[kMm7BossBarState] = 6;  /* hidden, as in a stage */
  ram[kMm7PlayerHealth] = (uint8_t)health;
}

static void Boss(int object, int health) {
  ram[kMm7BossBarState] = kMm7BarShown;
  ram[kMm7BossObject] = (uint8_t)object;
  ram[kMm7BossObject + 1] = (uint8_t)(object >> 8);
  ram[object + kMm7ObjectHealth] = (uint8_t)health;
}

static Mm7RumbleWatch Read(void) {
  Mm7RumbleWatch w;
  Mm7RumbleRead(ram, sizeof(ram), &w);
  return w;
}

int main(void) {
  Mm7RumbleWatch a, b;
  Mm7RumbleEvent e;

  /* Nothing changes: nothing happens. */
  Stage(28); a = Read(); b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleNone);

  /* No previous frame (first frame, or after a state load). */
  memset(&a, 0, sizeof(a));
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleNone);

  /* A 2-point hit, then a 4-point hit (from the recorded intro stage:
   * 28 -> 26 -> 25 -> 24 -> 22 ...). */
  Stage(28); a = Read(); ram[kMm7PlayerHealth] = 26; b = Read();
  e = Mm7RumbleCompare(&a, &b);
  CHECK(e.kind == kMm7RumbleHurt && e.amount == 2);
  a = b; ram[kMm7PlayerHealth] = 22; b = Read();
  e = Mm7RumbleCompare(&a, &b);
  CHECK(e.kind == kMm7RumbleHurt && e.amount == 4);

  /* A bigger hit rumbles harder and longer. */
  Mm7RumbleEffect small = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleHurt, 2}, 100);
  Mm7RumbleEffect big = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleHurt, 8}, 100);
  CHECK(big.low > small.low && big.high > small.high && big.ms > small.ms);

  /* Health to 0 is a lost life. */
  Stage(2); a = Read(); ram[kMm7PlayerHealth] = 0; b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleDeath);

  /* Refills, energy pickups and respawns go up: never an event. */
  Stage(0); a = Read(); ram[kMm7PlayerHealth] = 28; b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleNone);

  /* While the health bar is not drawn (stage loads, the death sequence,
   * menus), the player object's byte means nothing. */
  Stage(28); ram[kMm7HealthBarState] = 0; a = Read();
  ram[kMm7PlayerHealth] = 3; b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleNone);
  Stage(28); a = Read(); ram[kMm7HealthBarState] = 0; ram[kMm7PlayerHealth] = 0; b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleNone);

  /* Boss hit and boss defeated, through the boss bar's object. */
  Stage(28); Boss(0x19C0, 28); a = Read();
  ram[0x19C0 + kMm7ObjectHealth] = 25; b = Read();
  e = Mm7RumbleCompare(&a, &b);
  CHECK(e.kind == kMm7RumbleBossHit && e.amount == 3);
  a = b; ram[0x19C0 + kMm7ObjectHealth] = 0; b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleBossDefeated);

  /* The HUD masks the boss's health with $1F; so does the reader. */
  Stage(28); Boss(0x19C0, 0x80 | 20); a = Read();
  CHECK(a.boss_health == 20);

  /* The bar filling up as the boss appears is not a hit. */
  Stage(28); Boss(0x19C0, 0); a = Read();
  ram[0x19C0 + kMm7ObjectHealth] = 28; b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleNone);

  /* The bar moving to another object (a second phase) is not a defeat. */
  Stage(28); Boss(0x19C0, 10); a = Read();
  Boss(0x1A00, 0); b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleNone);

  /* The bar just appearing, or going away, is not an event. */
  Stage(28); a = Read(); Boss(0x19C0, 0); b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleNone);
  Stage(28); Boss(0x19C0, 5); a = Read(); ram[kMm7BossBarState] = 6; b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleNone);

  /* Mega Man's hit wins over the boss's on the same frame. */
  Stage(28); Boss(0x19C0, 28); a = Read();
  ram[kMm7PlayerHealth] = 24; ram[0x19C0 + kMm7ObjectHealth] = 27; b = Read();
  CHECK(Mm7RumbleCompare(&a, &b).kind == kMm7RumbleHurt);

  /* Strength scales both motors; a boss hit uses only the light motor. */
  Mm7RumbleEffect low = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleDeath, 2}, 40);
  Mm7RumbleEffect high = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleDeath, 2}, 100);
  CHECK(high.low == 65535 && low.low < high.low && low.ms == high.ms);
  Mm7RumbleEffect tap = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleBossHit, 1}, 100);
  CHECK(tap.low == 0 && tap.high > 0 && tap.ms > 0);
  Mm7RumbleEffect off = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleHurt, 4}, 0);
  CHECK(off.low == 0 && off.high == 0 && off.ms == 0);

  /* A boss object pointer past the end of RAM reads as 0, not out of bounds. */
  Stage(28); Boss(0x19C0, 5); ram[kMm7BossObject] = 0xFF; ram[kMm7BossObject + 1] = 0xFF;
  Mm7RumbleRead(ram, 0x2000, &a);
  CHECK(a.boss_health == 0);

  if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return 1; }
  puts("mm7_rumble_test: all checks passed");
  return 0;
}
