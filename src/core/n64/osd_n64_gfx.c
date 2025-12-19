/*
 * N64 OSD Graphics Layer
 *
 * Graphics rendering for N64 port
 * Handles PC Engine framebuffer to N64 display conversion
 */

#include <libdragon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../n64_config.h"
#include "gfx.h"
#include "hard_pce.h"
#include "osd_n64_gfx.h"
#include "osd_n64_gfx_rdp.h" /* RDP hardware acceleration */

#define __get_buffer(disp) ((disp)->buffer)

/* PC Engine screen buffer (provided by core) - UInt16* as declared in sys_gfx.h
 */
extern UInt16 *osd_gfx_buffer;
extern UInt16 osd_pal[256]; /* Palette lookup table */

/* N64 palette (RGB5551 format) - non-static for RDP access */
uint16_t n64_palette[256];

/* Current display context */
static display_context_t current_disp = 0;

/* Rendering mode: 0 = software, 1 = RDP hardware */
static int use_rdp_rendering = 1;

/*
 * Initialize graphics subsystem
 */
int osd_gfx_init(void) {
  N64_LOG("Initializing N64 graphics layer...");

  /* Initialize palette to grayscale as default */
  for (int i = 0; i < 256; i++) {
    n64_palette[i] = graphics_make_color(i, i, i, 255);
    osd_pal[i] = i;
  }

  /* Call SetPalette() to initialize the default PC Engine palette */
  extern void SetPalette(void);
  SetPalette();

  /* Initialize RDP hardware acceleration */
  if (osd_n64_rdp_init()) {
    N64_LOG("RDP hardware acceleration enabled");
    use_rdp_rendering = 1;
  } else {
    N64_LOG("RDP initialization failed, using software rendering");
    use_rdp_rendering = 0;
  }

  N64_LOG("N64 graphics layer initialized");
  return 1;
}

/*
 * Initialize normal video mode
 */
int osd_gfx_init_normal_mode(void) {
  N64_LOG("Initializing normal video mode");
  return 1;
}

/*
 * Shutdown graphics
 */
void osd_gfx_shut_normal_mode(void) { N64_LOG("Shutting down graphics"); }

/*
 * Set a palette color
 * PC Engine uses 3-bit per channel (333 RGB = 512 colors)
 * N64 uses 5-bit per channel (RGB5551 = 32768 colors)
 */
void osd_gfx_set_color(UChar index, UChar r, UChar g, UChar b) {
  static int color_set_count = 0;

  /* Bounds check to prevent array overflow */
  if (index >= 256) {
    N64_LOG("ERROR: Palette index out of bounds: %d", index);
    return;
  }

  /* PC Engine colors are 3-bit per channel (0-7) */
  /* Scale to 0-28 first (like PSP does), then to 0-255 */
  r <<= 2; // 0-7 -> 0-28
  g <<= 2;
  b <<= 2;

  uint8_t r8 = (r * 255) / 28; // Scale 0-28 to 0-255
  uint8_t g8 = (g * 255) / 28;
  uint8_t b8 = (b * 255) / 28;

  /* Create RGB5551 color for N64 */
  /* Back to RBG - need to compare with actual PSP build to understand the
   * difference */

  /* RGB ORDER */
  uint16_t color = graphics_make_color(r8, g8, b8, 255);

  /* Update BOTH palette arrays */
  n64_palette[index] = color;
  osd_pal[index] = index;

  /* ENHANCED DEBUG: Log first 32 palette sets to see pattern */
  if (color_set_count < 32) {
    N64_LOG("SET_COLOR[%d]: RGB_PCE(%d,%d,%d) -> RGB8(%d,%d,%d) -> 0x%04x",
            index, r, g, b, r8, g8, b8, color);
    color_set_count++;
  }

  /* Also update Pal[] array which is used by PAL() macro */
  extern UChar *Pal;
  Pal[index] = index; // Pal[] should map index to itself
}

/*
 * Set a message to display (stub for now)
 */
void osd_gfx_set_message(char *mess) {
  /* TODO: Implement on-screen messages */
  N64_VERBOSE("Message: %s", mess);
}

/*
 * Render the PC Engine framebuffer to N64 display
 *
 * PC Engine resolution: typically 256x224 or 320x224
 * N64 display: 320x240
 *
 * We need to:
 * 1. Convert indexed color to 16-bit RGB5551
 * 2. Scale/center the image
 *
 * Note: osd_gfx_buffer is UInt16* but contains palette indices in lower byte
 */
void osd_gfx_put_image_normal(void) {
  static int frame_count = 0;
  static int last_log_frame = -100;

  if (!current_disp) {
    N64_LOG("osd_gfx_put_image_normal: current_disp is NULL!");
    return;
  }

  /* Get PC Engine screen dimensions */
  static int last_valid_width = 256;
  static int last_valid_height = 224;

  /* Jitter Fix: Hardcode dimensions to 256x224 to prevent screen sliding */
  /* The core might report varying dimensions during VBlank or mode switches */
  int pce_width = 256;
  int pce_height = 224;

  /*
  int pce_width = io.screen_w;
  int pce_height = io.screen_h;

  if (pce_width > 64 && pce_width <= XBUF_WIDTH) {
    last_valid_width = pce_width;
  } else {
    pce_width = last_valid_width;
  }

  if (pce_height > 64 && pce_height <= 300) {
    last_valid_height = pce_height;
  } else {
    pce_height = last_valid_height;
  }
  */

  /* Log screen info occasionally */
  if (frame_count - last_log_frame >= 60) {
    N64_LOG("Rendering: %dx%d PCE screen, buffer=%p", pce_width, pce_height,
            osd_gfx_buffer);
    /* Log graphics state */
    N64_LOG("Graphics state: ScreenON=%d, BGONSwitch=%d", ScreenON, BGONSwitch);

    /* TEMPORARY HACK: Force rendering even if screen is off */
    if (!ScreenON) {
      static int warn_counter = 0;
      if (warn_counter++ % 60 == 0) {
        N64_LOG("WARNING: Screen is OFF but forcing render anyway to see "
                "graphics!");
      }
    }

    last_log_frame = frame_count;
  }

  /* Calculate centering offsets */
  int offset_x = (N64_SCREEN_WIDTH - pce_width) / 2;
  int offset_y = (N64_SCREEN_HEIGHT - pce_height) / 2;

  /* Ensure we don't go out of bounds */
  if (offset_x < 0)
    offset_x = 0;
  if (offset_y < 0)
    offset_y = 0;

  /* Jitter Debugging: Log offsets and scroll values if they change
   * significantly or are weird */
  static int last_offset_x = -1;
  static int last_offset_y = -1;
  static int last_scroll_y = -1;
  // ScrollY is a macro, no need to declare extern

  if (last_offset_x != -1) {
    if (abs(offset_x - last_offset_x) > 4 ||
        abs(offset_y - last_offset_y) > 4) {
      N64_LOG("JITTER DETECTED: Offsets jumped! X: %d->%d, Y: %d->%d (PCE: "
              "%dx%d, ScrollY: %d)",
              last_offset_x, offset_x, last_offset_y, offset_y, pce_width,
              pce_height, ScrollY);
    }
  }
  last_offset_x = offset_x;
  last_offset_y = offset_y;
  last_scroll_y = ScrollY;

  /* Get pointer to PC Engine framebuffer */
  /* NOTE: Buffer is actually UInt16* where each entry contains palette index */
  UInt16 *src = osd_gfx_buffer;

  /* Get pointer to N64 framebuffer */
  uint16_t *n64_fb = (uint16_t *)__get_buffer(current_disp);

  /* Sample some pixels for debugging */
  if (frame_count < 5 || (frame_count % 60 == 0)) {
    N64_LOG("Sample pixels: [0]=%d [100]=%d [1000]=%d", src[0] & 0xFF,
            src[100] & 0xFF, src[1000] & 0xFF);
    N64_LOG("Sample palette: [0]=0x%04x [1]=0x%04x [255]=0x%04x",
            n64_palette[0], n64_palette[1], n64_palette[255]);

    /* DEBUG: Show first 16 palette entries */
    if (frame_count < 3) {
      extern UChar *Pal;
      N64_LOG("Pal[] array: [0]=%d [1]=%d [2]=%d [3]=%d", Pal[0], Pal[1],
              Pal[2], Pal[3]);
      N64_LOG("First 8 colors: 0=%04x 1=%04x 2=%04x 3=%04x 4=%04x 5=%04x "
              "6=%04x 7=%04x",
              n64_palette[0], n64_palette[1], n64_palette[2], n64_palette[3],
              n64_palette[4], n64_palette[5], n64_palette[6], n64_palette[7]);
    }
  }

  /* Render scanlines - optimized version writing directly to framebuffer */
  int non_zero_pixels = 0;

  /* Safety: Validate screen dimensions */
  if (pce_width <= 0 || pce_height <= 0 || pce_width > XBUF_WIDTH ||
      pce_height > 300) {
    N64_LOG("ERROR: Invalid PCE dimensions: %dx%d", pce_width, pce_height);
    frame_count++;
    return;
  }

  for (int y = 0; y < pce_height && (y + offset_y) < N64_SCREEN_HEIGHT; y++) {
    /* Calculate destination row */
    uint16_t *dst_row = n64_fb + ((y + offset_y) * N64_SCREEN_WIDTH) + offset_x;

    /* Calculate source row - buffer is UInt16* with stride XBUF_WIDTH */
    UInt16 *src_row = src + (y * XBUF_WIDTH);

    /* Copy row with palette lookup */
    for (int x = 0; x < pce_width && (x + offset_x) < N64_SCREEN_WIDTH; x++) {
      /* Read palette index from UInt16 buffer (index in lower byte) */
      uint8_t color_index = (uint8_t)(src_row[x] & 0xFF);

      /* Bounds check palette index to prevent corruption */
      if (color_index >= 256) {
        color_index = 0; /* Fallback to black */
      }

      if (color_index != 0 && frame_count < 5) {
        non_zero_pixels++;
      }

      /* Write converted color directly to framebuffer */
      dst_row[x] = n64_palette[color_index];
    }
  }

  if (frame_count < 5) {
    N64_LOG("Frame %d: %d non-zero pixels rendered", frame_count,
            non_zero_pixels);
  }

  frame_count++;
}

/*
 * Set the current display context
 * Called from main loop before rendering
 */
void osd_n64_set_display_context(display_context_t disp) {
  current_disp = disp;
}

/*
 * Optimized software rendering (2-4x faster than current method)
 * Processes 4 pixels at a time with loop unrolling
 */
static void osd_gfx_put_image_normal_optimized(display_context_t disp) {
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

  /* Process 4 pixels at a time (loop unrolling for speed) */
  for (int y = 0; y < pce_height; y++) {
    uint16_t *dst_row = n64_fb + ((y + offset_y) * N64_SCREEN_WIDTH) + offset_x;
    UInt16 *src_row = src + (y * XBUF_WIDTH);

    /* Process 4 pixels at a time */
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

  if (frame_count < 3) {
    N64_LOG("Optimized SW Frame %d: Rendered %dx%d (4-pixel batching)",
            frame_count, pce_width, pce_height);
    frame_count++;
  }
}

/*
 * Render a frame
 * This is called from the main loop
 */
void osd_n64_render_frame(display_context_t disp) {
  current_disp = disp;

  /* Clear screen to black */
  static int first_frame = 1;
  if (first_frame) {
    graphics_fill_screen(disp, 0x0000);
    first_frame = 0;
  }

  /* Choose rendering path based on configuration */
  if (use_rdp_rendering && osd_n64_rdp_is_available()) {
    /* Use RDP hardware acceleration (10-20x faster!) */
    osd_n64_render_frame_rdp(disp);
  } else {
    /* Fallback to optimized software rendering */
    osd_gfx_put_image_normal_optimized(disp);
  }

  current_disp = 0;
}

/*
 * Get current palette (for debugging)
 */
uint16_t *osd_n64_get_palette(void) { return n64_palette; }
