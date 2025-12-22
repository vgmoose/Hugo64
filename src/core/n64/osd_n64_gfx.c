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
UInt16 *osd_gfx_buffer = NULL; /* PCE framebuffer */
UInt16 osd_pal[512]
    __attribute__((aligned(8))); /* Palette lookup table (RGB5551) */

/* Current display context */
static display_context_t current_disp = 0;

/* Rendering mode: 0 = software, 1 = RDP hardware */
static int use_rdp_rendering = 1;

/*
 * Initialize graphics subsystem
 */
int osd_gfx_init(void) {
  N64_LOG("Initializing N64 graphics layer...");

  /* Initialize palette to dark grey as default */
  for (int i = 0; i < 512; i++) {
    osd_pal[i] = 0x1081; /* Dark grey in RGB5551 */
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
void osd_gfx_set_color(UInt16 index, UChar r, UChar g, UChar b) {
  /* Bounds check to prevent array overflow */
  if (index >= 512) {
    return;
  }

  /* PC Engine colors are 3-bit per channel (0-7) */
  /* Scale to 0-31 (5-bit) for N64 RGB5551 */
  uint8_t r5 = (r * 31) / 7;
  uint8_t g5 = (g * 31) / 7;
  uint8_t b5 = (b * 31) / 7;

  /* Create RGB5551 color for N64 (Big Endian) */
  /* PCE index 0 of each 16-color palette is transparent */
  uint8_t a = (index & 15) == 0 ? 0 : 1;
  uint16_t color = (r5 << 11) | (g5 << 6) | (b5 << 1) | a;

  /* Store color directly in the palette used by the CORE */
  osd_pal[index] = color;

  /* Also update Pal[] array which tracks which PCE index maps to which OSD
   * index */
  /* For N64, it's a 1:1 mapping */
  extern UChar *Pal;
  if (index < 512) {
    Pal[index] = (UChar)(index & 0xFF); // Legacy Hugo logic needs this
  }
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
    N64_LOG("OSD: Normal mode shutdown");
  }
}

/*
 * Set the current display context
 * Called from main loop before rendering
 */
void osd_n64_set_display_context(display_context_t disp) {
  current_disp = disp;
}

/*
 * Render a frame
 * This is called from the main loop
 */
void osd_n64_render_frame(display_context_t disp) {
  current_disp = disp;

  /* Always use RDP rendering in 16-bit mode */
  if (osd_n64_rdp_is_available()) {
    osd_n64_render_frame_rdp(disp);
  }

  current_disp = 0;
}
