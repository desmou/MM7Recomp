#ifndef MM7_RUMBLE_DETECT_H
#define MM7_RUMBLE_DETECT_H

/* Mega Man 7 rumble: what happened this frame, read from work RAM.
 *
 * Pure and SDL-free, so tests/mm7_rumble_test.c can drive it with made-up
 * RAM. The game is never written; this only compares two frames.
 *
 * Addresses (bank $7E):
 *   $0BCE        health-bar state; 4 = drawn and updating   (HUD, $C0:4155)
 *   $0C2E        Mega Man's health, 0-28 (the player object is $0C00;
 *                every object keeps its health at +$2E)
 *   $0BD0        boss-bar state; 4 = drawn and updating     (HUD, $C0:422E)
 *   $0BD4/$0BD5  the object the boss bar shows; its health is
 *                (object + $2E) & $1F, as the HUD reads it
 *   $0B50        next free entry of the sound-request ring  ($C0:31C7)
 *   $0B52        the ring: 16 entries of {sound, argument}, index & $1E
 *
 * Sound requests used:
 *   $1B  an enemy destroyed (the shared routine at $C1:0165, 90 callers)
 *   $05  a fully charged shot ($D8:9B92), requested on the same frame as
 *   $03  the charge sound stopping; an enemy's own $05 ($C2:CA0B) has no $03
 */

#include <stddef.h>
#include <stdint.h>

enum {
  kMm7HealthBarState = 0x0BCE,
  kMm7BossBarState = 0x0BD0,
  kMm7BossObject = 0x0BD4,
  kMm7PlayerHealth = 0x0C2E,
  kMm7ObjectHealth = 0x2E,
  kMm7BarShown = 4,
  kMm7SoundWrite = 0x0B50,
  kMm7SoundRing = 0x0B52,
  kMm7SoundRingMask = 0x1E,
  kMm7SoundEnemyDestroyed = 0x1B,
  kMm7SoundChargedShot = 0x05,
  kMm7SoundChargeStop = 0x03,
};

typedef struct Mm7RumbleWatch {
  int valid;
  int health_bar, health;
  int boss_bar, boss_object, boss_health;
  int sound_write;
} Mm7RumbleWatch;

/* Strongest first: when several happen on one frame, the first wins. */
typedef enum Mm7RumbleKind {
  kMm7RumbleNone = 0,
  kMm7RumbleBossDestroyed,
  kMm7RumbleDestroyed,       /* Mega Man */
  kMm7RumbleHit,             /* Mega Man */
  kMm7RumbleChargedShot,
  kMm7RumbleBossHit,
  kMm7RumbleEnemyDestroyed,
  kMm7RumbleKindCount
} Mm7RumbleKind;

typedef struct Mm7RumbleEvent {
  Mm7RumbleKind kind;
  int amount;  /* health lost, for Hit and BossHit */
} Mm7RumbleEvent;

/* Read this frame's values from ram (ram_size bytes from $7E:0000). */
void Mm7RumbleRead(const uint8_t *ram, size_t ram_size, Mm7RumbleWatch *out);

/* Compare the previous frame with this one; ram is this frame's, for the
 * sounds requested since. Returns the strongest event, or kMm7RumbleNone
 * when nothing happened or prev is not valid. A refill, a new stage or a bar
 * that has just appeared is never an event. */
Mm7RumbleEvent Mm7RumbleCompare(const Mm7RumbleWatch *prev, const Mm7RumbleWatch *now,
                                const uint8_t *ram, size_t ram_size);

/* Enemy-destroyed taps closer together than this many frames are dropped,
 * so a screen of small enemies does not buzz. */
enum { kMm7EnemyTapFrames = 12 };

typedef struct Mm7RumbleLimiter {
  int tapped;
  uint32_t last_tap;
} Mm7RumbleLimiter;

/* 1 if the event should play at this frame (and note it), 0 if dropped. */
int Mm7RumbleAllow(Mm7RumbleLimiter *limiter, Mm7RumbleKind kind, uint32_t frame);

typedef struct Mm7RumbleEffect {
  uint16_t low, high;   /* motor strengths, 0-65535 */
  uint32_t ms;
} Mm7RumbleEffect;

/* The effect for an event at strength_percent: 100 is the shared table
 * (the same as Mega Man V's); other values scale both motors, capped at
 * full. 0 is silent. */
Mm7RumbleEffect Mm7RumbleEffectFor(Mm7RumbleEvent event, int strength_percent);

#endif /* MM7_RUMBLE_DETECT_H */
