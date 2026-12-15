#ifndef MM7_RUMBLE_DETECT_H
#define MM7_RUMBLE_DETECT_H

/* Mega Man 7 rumble: what happened this frame, read from work RAM.
 *
 * Pure and SDL-free, so tests/mm7_rumble_test.c can drive it with made-up
 * RAM. The game is never written; this only compares two frames.
 *
 * Addresses (bank $7E), from the HUD code at $C0:4155-$C0:42B4:
 *   $0BCE        health-bar state; 4 = drawn and updating
 *   $0C2E        Mega Man's health, 0-28 (the player object is $0C00;
 *                every object keeps its health at +$2E)
 *   $0BD0        boss-bar state; 4 = drawn and updating
 *   $0BD4/$0BD5  the object the boss bar shows; its health is
 *                (object + $2E) & $1F, as the HUD reads it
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
};

typedef struct Mm7RumbleWatch {
  int valid;
  int health_bar, health;
  int boss_bar, boss_object, boss_health;
} Mm7RumbleWatch;

typedef enum Mm7RumbleKind {
  kMm7RumbleNone = 0,
  kMm7RumbleHurt,
  kMm7RumbleDeath,
  kMm7RumbleBossHit,
  kMm7RumbleBossDefeated,
} Mm7RumbleKind;

typedef struct Mm7RumbleEvent {
  Mm7RumbleKind kind;
  int amount;  /* health lost, for Hurt and BossHit */
} Mm7RumbleEvent;

/* Read this frame's values from ram (ram_size bytes from $7E:0000). */
void Mm7RumbleRead(const uint8_t *ram, size_t ram_size, Mm7RumbleWatch *out);

/* Compare the previous frame with this one. Returns the strongest event, or
 * kMm7RumbleNone when nothing happened or prev is not valid. A refill, a new
 * stage or a bar that has just appeared is never an event. */
Mm7RumbleEvent Mm7RumbleCompare(const Mm7RumbleWatch *prev, const Mm7RumbleWatch *now);

typedef struct Mm7RumbleEffect {
  uint16_t low, high;   /* motor strengths, 0-65535 */
  uint32_t ms;
} Mm7RumbleEffect;

/* The effect for an event at strength_percent (0-100). */
Mm7RumbleEffect Mm7RumbleEffectFor(Mm7RumbleEvent event, int strength_percent);

#endif /* MM7_RUMBLE_DETECT_H */
