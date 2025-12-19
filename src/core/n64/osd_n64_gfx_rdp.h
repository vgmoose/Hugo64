/*
 * N64 RDP-Accelerated Graphics Rendering Header
 */

#ifndef OSD_N64_GFX_RDP_H
#define OSD_N64_GFX_RDP_H

#include <libdragon.h>

/*
 * Initialize RDP rendering system
 * Returns 1 on success, 0 on failure
 */
int osd_n64_rdp_init(void);

/*
 * Shutdown RDP rendering
 */
void osd_n64_rdp_shutdown(void);

/*
 * Render a frame using RDP hardware acceleration
 */
void osd_n64_render_frame_rdp(display_context_t disp);

/*
 * Check if RDP rendering is available
 * Returns 1 if initialized, 0 otherwise
 */
int osd_n64_rdp_is_available(void);

#endif /* OSD_N64_GFX_RDP_H */
