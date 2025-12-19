/*
 * N64 OSD Graphics Layer Header
 */

#ifndef _OSD_N64_GFX_H
#define _OSD_N64_GFX_H

#include "../cleantyp.h"
#include <libdragon.h>

/* Graphics initialization and cleanup */
int osd_gfx_init(void);
int osd_gfx_init_normal_mode(void);
void osd_gfx_shut_normal_mode(void);

/* Palette management */
void osd_gfx_set_color(UChar index, UChar r, UChar g, UChar b);

/* Rendering */
void osd_gfx_put_image_normal(void);
void osd_gfx_set_message(char *mess);

/* N64-specific functions */
void osd_n64_set_display_context(display_context_t disp);
void osd_n64_render_frame(display_context_t disp);
uint16_t *osd_n64_get_palette(void);

#endif /* _OSD_N64_GFX_H */
