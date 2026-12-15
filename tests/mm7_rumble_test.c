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
  ram[kMm7SoundWrite] = 0x1A;  /* the ring is about to wrap */
}

static void Boss(int object, int health) {
  ram[kMm7BossBarState] = kMm7BarShown;
  ram[kMm7BossObject] = (uint8_t)object;
  ram[kMm7BossObject + 1] = (uint8_t)(object >> 8);
  ram[object + kMm7ObjectHealth] = (uint8_t)health;
}

/* What the game's sound routine at $C0:320C does. */
static void Sound(int id, int arg) {
  const int x = ram[kMm7SoundWrite];
  ram[kMm7SoundRing + x] = (uint8_t)id;
  ram[kMm7SoundRing + x + 1] = (uint8_t)arg;
  ram[kMm7SoundWrite] = (uint8_t)((x + 2) & kMm7SoundRingMask);
}

static Mm7RumbleWatch Read(void) {
  Mm7RumbleWatch w;
  Mm7RumbleRead(ram, sizeof(ram), &w);
  return w;
}

static Mm7RumbleKind Kind(const Mm7RumbleWatch *a, const Mm7RumbleWatch *b) {
  return Mm7RumbleCompare(a, b, ram, sizeof(ram)).kind;
}

static int Level(Mm7RumbleEffect e) { return e.low + e.high; }

int main(void) {
  Mm7RumbleWatch a, b;
  Mm7RumbleEvent e;

  /* Nothing changes: nothing happens. */
  Stage(28); a = Read(); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);

  /* No previous frame (first frame, or after a state load). */
  memset(&a, 0, sizeof(a));
  CHECK(Kind(&a, &b) == kMm7RumbleNone);

  /* Hits, as recorded in the intro stage: 28 -> 26 -> 22. */
  Stage(28); a = Read(); ram[kMm7PlayerHealth] = 26; b = Read();
  e = Mm7RumbleCompare(&a, &b, ram, sizeof(ram));
  CHECK(e.kind == kMm7RumbleHit && e.amount == 2);
  a = b; ram[kMm7PlayerHealth] = 22; b = Read();
  e = Mm7RumbleCompare(&a, &b, ram, sizeof(ram));
  CHECK(e.kind == kMm7RumbleHit && e.amount == 4);

  /* A hit rumbles 150-250 ms, harder and longer for more damage. */
  Mm7RumbleEffect h1 = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleHit, 1}, 100);
  Mm7RumbleEffect h8 = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleHit, 8}, 100);
  Mm7RumbleEffect h28 = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleHit, 28}, 100);
  CHECK(h1.ms == 150 && h8.ms == 250 && h28.ms == 250);
  CHECK(h8.low > h1.low && h8.high > h1.high);
  CHECK(h1.low == 0x9000 && h8.low == 0xC000);

  /* Health to 0 is Mega Man destroyed; a pit sets it to 0 too. */
  Stage(2); a = Read(); ram[kMm7PlayerHealth] = 0; b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleDestroyed);
  Stage(28); a = Read(); ram[kMm7PlayerHealth] = 0; b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleDestroyed);

  /* Refills, energy pickups and respawns go up: never an event. */
  Stage(0); a = Read(); ram[kMm7PlayerHealth] = 28; b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);

  /* While the health bar is not drawn (stage loads, the death sequence,
   * menus), the player object's byte and the sounds mean nothing. */
  Stage(28); ram[kMm7HealthBarState] = 0; a = Read();
  ram[kMm7PlayerHealth] = 3; Sound(0x1B, 0); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);
  Stage(28); a = Read(); ram[kMm7HealthBarState] = 0; ram[kMm7PlayerHealth] = 0; b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);

  /* Boss hit and boss destroyed, through the boss bar's object. */
  Stage(28); Boss(0x19C0, 28); a = Read();
  ram[0x19C0 + kMm7ObjectHealth] = 25; b = Read();
  e = Mm7RumbleCompare(&a, &b, ram, sizeof(ram));
  CHECK(e.kind == kMm7RumbleBossHit && e.amount == 3);
  a = b; ram[0x19C0 + kMm7ObjectHealth] = 0; b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleBossDestroyed);

  /* The HUD masks the boss's health with $1F; so does the reader. */
  Stage(28); Boss(0x19C0, 0x80 | 20); a = Read();
  CHECK(a.boss_health == 20);

  /* The bar filling up as the boss appears is not a hit. */
  Stage(28); Boss(0x19C0, 0); a = Read();
  ram[0x19C0 + kMm7ObjectHealth] = 28; b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);

  /* The bar moving to another object (a second phase) is not a defeat. */
  Stage(28); Boss(0x19C0, 10); a = Read();
  Boss(0x1A00, 0); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);

  /* The bar just appearing, or going away, is not an event. */
  Stage(28); a = Read(); Boss(0x19C0, 0); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);
  Stage(28); Boss(0x19C0, 5); a = Read(); ram[kMm7BossBarState] = 6; b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);

  /* An enemy destroyed: sound $1B, wherever it lands in the ring. */
  Stage(28); a = Read(); Sound(0x01, 0); Sound(0x18, 0x23); Sound(0x1B, 0x23); b = Read();
  CHECK(a.sound_write == 0x1A && b.sound_write == 0x00);  /* wrapped */
  CHECK(Kind(&a, &b) == kMm7RumbleEnemyDestroyed);
  /* The damage sound alone ($18) is not a kill. */
  Stage(28); a = Read(); Sound(0x18, 0x40); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);
  /* A sound already in the ring from before is not new. */
  Stage(28); Sound(0x1B, 0); a = Read(); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);

  /* A charged shot: $05 with the charge sound stopping ($03) on the same
   * frame, as Mega Man releases it. An enemy's $05 alone is not his. */
  Stage(28); a = Read(); Sound(0x03, 0); Sound(0x05, 0); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleChargedShot);
  Stage(28); a = Read(); Sound(0x05, 0); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);
  /* A half charge ($03 then $04) is not a charged shot. */
  Stage(28); a = Read(); Sound(0x03, 0); Sound(0x04, 0); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleNone);

  /* Strongest wins on one frame. */
  Stage(28); Boss(0x19C0, 28); a = Read();
  ram[kMm7PlayerHealth] = 24; ram[0x19C0 + kMm7ObjectHealth] = 27; Sound(0x1B, 0); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleHit);
  Stage(28); Boss(0x19C0, 2); a = Read();
  ram[kMm7PlayerHealth] = 26; ram[0x19C0 + kMm7ObjectHealth] = 0; b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleBossDestroyed);
  Stage(28); a = Read(); Sound(0x1B, 0); Sound(0x03, 0); Sound(0x05, 0); b = Read();
  CHECK(Kind(&a, &b) == kMm7RumbleChargedShot);

  /* Enemy taps: at most one per 12 frames; nothing else is limited. */
  Mm7RumbleLimiter lim = {0, 0};
  CHECK(Mm7RumbleAllow(&lim, kMm7RumbleEnemyDestroyed, 100));
  CHECK(!Mm7RumbleAllow(&lim, kMm7RumbleEnemyDestroyed, 104));
  CHECK(!Mm7RumbleAllow(&lim, kMm7RumbleEnemyDestroyed, 111));
  CHECK(Mm7RumbleAllow(&lim, kMm7RumbleEnemyDestroyed, 112));
  CHECK(Mm7RumbleAllow(&lim, kMm7RumbleHit, 113));
  CHECK(Mm7RumbleAllow(&lim, kMm7RumbleChargedShot, 113));
  CHECK(!Mm7RumbleAllow(&lim, kMm7RumbleNone, 200));

  /* The shared table at Medium (100%), the same as Mega Man V's. */
  Mm7RumbleEffect boss = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleBossDestroyed, 0}, 100);
  Mm7RumbleEffect dead = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleDestroyed, 0}, 100);
  Mm7RumbleEffect shot = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleChargedShot, 0}, 100);
  Mm7RumbleEffect tap = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleEnemyDestroyed, 0}, 100);
  Mm7RumbleEffect bhit = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleBossHit, 1}, 100);
  CHECK(boss.low == 0xFFFF && boss.high == 0xC000 && boss.ms == 1200);
  CHECK(dead.low == 0xFFFF && dead.high == 0xA000 && dead.ms == 600);
  CHECK(shot.low == 0x2800 && shot.high == 0x7000 && shot.ms == 100);
  CHECK(tap.low == 0x1800 && tap.high == 0x3800 && tap.ms == 70);
  CHECK(bhit.low == 0x2000 && bhit.high == 0x4800 && bhit.ms == 70);
  /* ... ordered strongest first, like the event kinds. */
  CHECK(Level(boss) > Level(dead) && Level(dead) > Level(h8) && Level(h1) > Level(shot) &&
        Level(shot) > Level(bhit) && Level(bhit) > Level(tap));

  /* Strength scales both motors, capped at full; 0 is silent. */
  Mm7RumbleEffect low = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleChargedShot, 0}, 60);
  Mm7RumbleEffect high = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleChargedShot, 0}, 130);
  Mm7RumbleEffect capped = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleDestroyed, 0}, 130);
  CHECK(low.low < shot.low && shot.low < high.low && low.ms == shot.ms);
  CHECK(capped.low == 0xFFFF && capped.high == 0xD000);
  Mm7RumbleEffect off = Mm7RumbleEffectFor((Mm7RumbleEvent){kMm7RumbleHit, 4}, 0);
  CHECK(off.low == 0 && off.high == 0 && off.ms == 0);

  /* A boss object pointer past the end of RAM reads as 0, not out of bounds. */
  Stage(28); Boss(0x19C0, 5); ram[kMm7BossObject] = 0xFF; ram[kMm7BossObject + 1] = 0xFF;
  Mm7RumbleRead(ram, 0x2000, &a);
  CHECK(a.boss_health == 0);

  if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return 1; }
  puts("mm7_rumble_test: all checks passed");
  return 0;
}
