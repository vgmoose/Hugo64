/*
 * N64 RDP-Accelerated Graphics Rendering
 *
 * Attempts to do hardware-accelerated rendering using the N64's RDP (Reality
 * Display Processor)
 *
 * This is not yet fully working, and is left here for reference.
 */

#include <libdragon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../n64_config.h"
#include "gfx.h"
#include "hard_pce.h"
#include "osd_n64_gfx.h"

/* RDP headers */
#include <rdpq.h>
#include <rdpq_mode.h>
#include <rdpq_rect.h>

/* External references */
extern UInt16 *osd_gfx_buffer;    /* PC Engine framebuffer */
extern uint16_t n64_palette[256]; /* N64 palette (RGB5551) */

/* RDP texture buffer - stores converted RGB5551 framebuffer */
static uint16_t *rdp_texture_buffer = NULL;
static surface_t rdp_texture_surface;

/* RDP initialization state */
static int rdp_initialized = 0;

/*
 * Initialize RDP rendering system
 */
int osd_n64_rdp_init(void) {
  N64_LOG("Initializing RDP rendering...");

  /* Initialize RDPQ library */
  rdpq_init();

  /* Allocate texture buffer for PC Engine framebuffer (256x224 RGB5551) */
  /* Size: 256 * 224 * 2 bytes = 112KB */
  rdp_texture_buffer =
      (uint16_t *)malloc_uncached(256 * 224 * sizeof(uint16_t));
  if (!rdp_texture_buffer) {
    N64_LOG("ERROR: Failed to allocate RDP texture buffer!");
    return 0;
  }

  /* Clear texture buffer */
  memset(rdp_texture_buffer, 0, 256 * 224 * sizeof(uint16_t));

  /* Create surface for the texture */
  rdp_texture_surface =
      surface_make_linear(rdp_texture_buffer, FMT_RGBA16, /* RGB5551 format */
                          256,                            /* Width */
                          224                             /* Height */
      );

  rdp_initialized = 1;
  N64_LOG("RDP rendering initialized successfully");
  return 1;
}

/*
 * Shutdown RDP rendering
 */
void osd_n64_rdp_shutdown(void) {
  if (rdp_texture_buffer) {
    free_uncached(rdp_texture_buffer);
    rdp_texture_buffer = NULL;
  }
  rdp_initialized = 0;
  N64_LOG("RDP rendering shutdown");
}

/*
 * Convert PC Engine framebuffer to RGB5551 texture
 * This is done on the CPU, then uploaded to TMEM for RDP rendering
 */
static void convert_framebuffer_to_texture(void) {
  UInt16 *src = osd_gfx_buffer;
  uint16_t *dst = rdp_texture_buffer;

  /* Convert 256x224 indexed color to RGB5551 */
  for (int y = 0; y < 224; y++) {
    for (int x = 0; x < 256; x++) {
      /* Read palette index from source buffer */
      uint8_t color_index = (uint8_t)(src[y * XBUF_WIDTH + x] & 0xFF);

      /* Bounds check */
      if (color_index >= 256) {
        color_index = 0;
      }

      /* Write RGB5551 color to texture */
      dst[y * 256 + x] = n64_palette[color_index];
    }
  }

  /* Ensure texture data is written to memory */
  data_cache_hit_writeback(rdp_texture_buffer, 256 * 224 * sizeof(uint16_t));
}

/*
 * Render frame using RDP hardware acceleration
 */
void osd_n64_render_frame_rdp(display_context_t disp) {
  static int frame_count = 0;
  static uint32_t total_convert_time = 0;
  static uint32_t total_upload_time = 0;
  static uint32_t total_draw_time = 0;

  if (!rdp_initialized) {
    debugf("[RDP] ERROR: RDP not initialized!\n");
    return;
  }

  if (!disp) {
    debugf("[RDP] ERROR: display_context is NULL!\n");
    return;
  }

  /* Profile: Start total frame timing */
  uint32_t frame_start = get_ticks();

  /* Convert PC Engine framebuffer to RGB5551 texture */
  uint32_t convert_start = get_ticks();
  convert_framebuffer_to_texture();
  uint32_t convert_time = get_ticks() - convert_start;
  total_convert_time += convert_time;

  /* Attach RDP to the display */
  rdpq_attach(disp, NULL);

  /* Set render mode to copy mode (fast blit, no blending) */
  rdpq_set_mode_copy(false); /* false = no alpha compare */

  /* Load texture into TMEM using rdpq_tex_upload */
  uint32_t upload_start = get_ticks();
  rdpq_tex_upload(TILE0, &rdp_texture_surface, NULL);
  uint32_t upload_time = get_ticks() - upload_start;
  total_upload_time += upload_time;

  /* Calculate centering offsets */
  int offset_x = (N64_SCREEN_WIDTH - 256) / 2;
  int offset_y = (N64_SCREEN_HEIGHT - 224) / 2;

  /* Draw the texture as a rectangle */
  uint32_t draw_start = get_ticks();
  rdpq_texture_rectangle(TILE0, offset_x, offset_y,      /* Screen position */
                         offset_x + 256, offset_y + 224, /* Screen size */
                         0, 0 /* Texture coordinates */
  );
  uint32_t draw_time = get_ticks() - draw_start;
  total_draw_time += draw_time;

  /* Detach RDP */
  rdpq_detach();

  uint32_t frame_time = get_ticks() - frame_start;

  /* Log performance every 60 frames */
  frame_count++;
  if (frame_count % 60 == 0) {
    uint32_t avg_convert = total_convert_time / 60;
    uint32_t avg_upload = total_upload_time / 60;
    uint32_t avg_draw = total_draw_time / 60;
    uint32_t avg_total = (avg_convert + avg_upload + avg_draw);

    debugf("[RDP PROFILE] Frame %d: Convert=%lu, Upload=%lu, Draw=%lu, "
           "Total=%lu ticks\n",
           frame_count, avg_convert, avg_upload, avg_draw, avg_total);
    debugf(
        "[RDP PROFILE] Breakdown: Convert=%.1f%%, Upload=%.1f%%, Draw=%.1f%%\n",
        (avg_convert * 100.0f) / avg_total, (avg_upload * 100.0f) / avg_total,
        (avg_draw * 100.0f) / avg_total);

    /* Reset counters */
    total_convert_time = 0;
    total_upload_time = 0;
    total_draw_time = 0;
  }
}

/*
 * Check if RDP rendering is available
 */
int osd_n64_rdp_is_available(void) { return rdp_initialized; }
