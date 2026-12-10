#ifndef MM7_BACKGROUND_H
#define MM7_BACKGROUND_H

#include <stdint.h>

#include "snes/metatile_background.h"   /* SnesMetatileProfile */

struct Snes;
struct Ppu;

/* Feed ws_shadow the stage's own level data for the widescreen margins. See
 * mm7_background.c for why this is a local copy of the engine provider. */
void Mm7BackgroundConfigureMargins(struct Snes *snes, struct Ppu *ppu, uint8_t *ram,
                                   const SnesMetatileProfile *profile);

#endif
