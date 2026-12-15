#ifndef MM7_WIDESCREEN_H
#define MM7_WIDESCREEN_H

/* Mega Man 7 widescreen presentation.
 *
 * The host owns the frame width (prepare_frame below) and the launcher's
 * Mods-page entry (SnesWidescreenMod). This title owns the per-frame policy:
 * which screens may show margins and how wide they are. With widescreen off
 * every path here is inert and the picture is the authentic 256x224 field.
 * Guest state (camera, collision, AI, RNG) is never written. */

struct SnesWidescreenMod;
struct SnesConfigBinding;

/* The [MegaMan7] config.ini keys this module owns. src/main.c registers
 * them, with the other modules', before the host parses config.ini. */
const struct SnesConfigBinding *Mm7WidescreenConfigBindings(int *count);

const struct SnesWidescreenMod *Mm7WidescreenMod(void);

/* SnesDesktopHostGame.after_config: widescreen is experimental, so a fresh
 * install starts at 4:3 (the host's first-run config.ini turns it on for a
 * native-widescreen title). */
void Mm7WidescreenAfterConfig(void);

/* SnesDesktopHostGame.prepare_frame */
void Mm7WidescreenPrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h);

/* Per-frame margin policy. Call before rasterizing the field. */
void Mm7WidescreenApplyFramePolicy(void);

#endif /* MM7_WIDESCREEN_H */
