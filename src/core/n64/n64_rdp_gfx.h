/*
 * N64 RDP-Accelerated Graphics Rendering
 *
 * This file provides hardware-accelerated rendering using the N64's RDP
 * (Reality Display Processor) for performance improvements.
 *
 * TODO: Replace osd_gfx_put_image_normal() in osd_n64_gfx.c
 */

#include "../../n64_config.h"
#include "osd_n64_gfx.h"
#include <libdragon.h>

/* External references */
extern UInt16 *osd_gfx_buffer;    /* PC Engine framebuffer (palette indices) */
extern uint16_t n64_palette[256]; /* N64 RGB5551 palette */

/*
 * This method uses the RDP to do palette lookup in hardware:
 * 1. Load palette as a Texture Lookup Table (TLUT)
 * 2. Load framebuffer as CI8 (8-bit color index) texture
 * 3. Draw textured rectangle - RDP converts indices to RGB automatically
 */

void osd_gfx_put_image_normal_rdp(display_context_t disp) {
  static int frame_count = 0;

  if (!disp) {
    N64_LOG("osd_gfx_put_image_normal_rdp: disp is NULL!");
    return;
  }

  /* PC Engine screen dimensions (hardcoded to avoid jitter) */
  int pce_width = 256;
  int pce_height = 224;

  /* Calculate centering offsets */
  int offset_x = (N64_SCREEN_WIDTH - pce_width) / 2;
  int offset_y = (N64_SCREEN_HEIGHT - pce_height) / 2;

  /* Ensure framebuffer is in cached memory for RDP access */
  data_cache_hit_writeback(osd_gfx_buffer,
                           XBUF_WIDTH * XBUF_HEIGHT * sizeof(UInt16));
  data_cache_hit_writeback(n64_palette, 256 * sizeof(uint16_t));

  /* Initialize RDP */
  rdp_sync(SYNC_PIPE);
  rdp_set_default_clipping();

  /* Set up for texture copy mode */
  rdp_enable_texture_copy();

  /* Load palette as TLUT (Texture Lookup Table) */
  /* This tells the RDP how to convert 8-bit indices to 16-bit RGB */
  rdp_load_tlut(0,          /* TLUT index (0-3) */
                256,        /* Number of colors */
                n64_palette /* Palette data (RGB5551) */
  );

  /* Load PC Engine framebuffer as CI8 texture */
  /* CI8 = Color Index 8-bit (palette mode) */
  rdp_load_texture(0,               /* Texture slot */
                   0,               /* Mipmap level */
                   MIRROR_DISABLED, /* No mirroring */
                   osd_gfx_buffer,  /* Source data */
                   FMT_CI8,         /* Format: 8-bit color index */
                   pce_width,       /* Width */
                   pce_height       /* Height */
  );

  /* Draw textured rectangle - RDP does palette lookup in hardware! */
  rdp_draw_textured_rectangle_scaled(
      0,                                           /* Tile index */
      offset_x, offset_y,                          /* Destination X, Y */
      offset_x + pce_width, offset_y + pce_height, /* Destination X2, Y2 */
      0, 0,                                        /* Source X, Y */
      1.0, 1.0                                     /* X scale, Y scale */
  );

  /* Wait for RDP to finish */
  rdp_sync(SYNC_PIPE);

  /* Debug logging (first few frames only) */
  if (frame_count < 5) {
    N64_LOG("RDP Frame %d: Rendered %dx%d at (%d,%d)", frame_count, pce_width,
            pce_height, offset_x, offset_y);
  }

  frame_count++;
}

/*
 * If RDP TLUT support isn't available, this is a slightly optimized software
 * implementation.
 */

void osd_gfx_put_image_normal_optimized(display_context_t disp) {
  static int frame_count = 0;

  if (!disp) {
    N64_LOG("osd_gfx_put_image_normal_optimized: disp is NULL!");
    return;
  }

  /* PC Engine screen dimensions */
  int pce_width = 256;
  int pce_height = 224;

  /* Calculate centering offsets */
  int offset_x = (N64_SCREEN_WIDTH - pce_width) / 2;
  int offset_y = (N64_SCREEN_HEIGHT - pce_height) / 2;

  /* Get pointers */
  UInt16 *src = osd_gfx_buffer;
  uint16_t *n64_fb = (uint16_t *)__get_buffer(disp);

  /* Ensure source buffer is coherent */
  data_cache_hit_writeback(src, XBUF_WIDTH * XBUF_HEIGHT * sizeof(UInt16));

  for (int y = 0; y < pce_height; y++) {
    uint16_t *dst_row = n64_fb + ((y + offset_y) * N64_SCREEN_WIDTH) + offset_x;
    UInt16 *src_row = src + (y * XBUF_WIDTH);

    /* Process 4 pixels at a time (loop unrolling) */
    int x;
    for (x = 0; x < pce_width - 3; x += 4) {
      /* Read 4 palette indices */
      uint8_t idx0 = (uint8_t)(src_row[x + 0] & 0xFF);
      uint8_t idx1 = (uint8_t)(src_row[x + 1] & 0xFF);
      uint8_t idx2 = (uint8_t)(src_row[x + 2] & 0xFF);
      uint8_t idx3 = (uint8_t)(src_row[x + 3] & 0xFF);

      /* Write 4 converted pixels */
      dst_row[x + 0] = n64_palette[idx0];
      dst_row[x + 1] = n64_palette[idx1];
      dst_row[x + 2] = n64_palette[idx2];
      dst_row[x + 3] = n64_palette[idx3];
    }

    /* Handle remaining pixels (0-3) */
    for (; x < pce_width; x++) {
      uint8_t idx = (uint8_t)(src_row[x] & 0xFF);
      dst_row[x] = n64_palette[idx];
    }
  }

  /* Ensure framebuffer is written back to memory */
  data_cache_hit_writeback(n64_fb, N64_SCREEN_WIDTH * N64_SCREEN_HEIGHT *
                                       sizeof(uint16_t));

  if (frame_count < 5) {
    N64_LOG("Optimized SW Frame %d: Rendered %dx%d", frame_count, pce_width,
            pce_height);
  }

  frame_count++;
}

/*
 * Try RDP first, fall back to software if RDP fails.
 */

static int rdp_available = -1; /* -1 = unknown, 0 = no, 1 = yes */

void osd_gfx_put_image_normal_hybrid(display_context_t disp) {
  /* First time: detect if RDP TLUT is available */
  if (rdp_available == -1) {
    /* Try to initialize RDP */
    rdp_init();

/* Check if TLUT functions are available */
#ifdef RDP_ENABLE_TLUT
    rdp_available = 1;
    N64_LOG("RDP TLUT support detected - using hardware acceleration");
#else
    rdp_available = 0;
    N64_LOG("RDP TLUT not available - using optimized software rendering");
#endif
  }

  /* Use appropriate method */
  if (rdp_available) {
    osd_gfx_put_image_normal_rdp(disp);
  } else {
    osd_gfx_put_image_normal_optimized(disp);
  }
}

/* Helper macro for getting display buffer */
#ifndef __get_buffer
#define __get_buffer(disp) ((disp)->buffer)
#endif
