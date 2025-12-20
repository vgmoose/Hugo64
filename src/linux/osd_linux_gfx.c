/*
 * Linux/Mac OSD Graphics Layer
 * Based on original Hugo's osd_sdl_gfx.c
 */

#include <SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "pce.h"

// External graphics buffer (declared in osd_linux_machine.c)
extern UInt16 *XBuf;
extern UInt16 *osd_gfx_buffer;

// SDL screen (declared in linux_main.c)
extern SDL_Surface *screen;

// Palette (RGB565 format for 16-bit display)
UInt16 osd_pal[512];

// Graphics driver list (required by core)
osd_gfx_driver osd_gfx_driver_list[3] = {
    {osd_gfx_init, osd_gfx_init_normal_mode, osd_gfx_put_image_normal,
     osd_gfx_shut_normal_mode},
    {osd_gfx_init, osd_gfx_init_normal_mode, osd_gfx_put_image_normal,
     osd_gfx_shut_normal_mode},
    {osd_gfx_init, osd_gfx_init_normal_mode, osd_gfx_put_image_normal,
     osd_gfx_shut_normal_mode}};

int osd_gfx_init(void) {
  printf("osd_gfx_init called\\n");

  // Initialize the default PC Engine palette
  extern void SetPalette(void);
  SetPalette();

  return 1;
}

int osd_gfx_init_normal_mode(void) {
  printf("osd_gfx_init_normal_mode called\\n");
  return 1;
}

void osd_gfx_shut_normal_mode(void) {
  printf("osd_gfx_shut_normal_mode called\\n");
}

// Render graphics buffer to screen
void osd_gfx_put_image_normal(void) {
  if (!screen || !osd_gfx_buffer) {
    return;
  }

  static int frame_count = 0;
  if (frame_count++ % 60 == 0) {
    printf("OSD: Rendering frame %d (io.screen_w=%d, io.screen_h=%d)\\n",
           frame_count, io.screen_w, io.screen_h);

    // Diagnostic: Check if palette or buffer is empty
    int non_zero_pal = 0;
    for (int i = 0; i < 256; i++)
      if (osd_pal[i] != 0)
        non_zero_pal++;

    int non_zero_pixels = 0;
    for (int i = 0; i < io.screen_w * io.screen_h; i++) {
      if (osd_gfx_buffer[i] != 0)
        non_zero_pixels++;
    }
    printf("OSD: Diagnostic: %d non-zero palette entries, %d/%d non-zero "
           "pixels in buffer\\n",
           non_zero_pal, non_zero_pixels, io.screen_w * io.screen_h);
  }

  // Lock surface if needed
  if (SDL_MUSTLOCK(screen)) {
    if (SDL_LockSurface(screen) < 0) {
      return;
    }
  }

  // Copy scanlines from buffer to screen
  // Buffer contains palette indices in lower byte of UInt16, convert to RGB
  // using palette
  uint16_t *pixels = (uint16_t *)screen->pixels;
  int screen_pitch =
      screen->pitch / 2; // pitch is in bytes, we need uint16_t count

  for (int y = 0; y < io.screen_h && y < screen->h; y++) {
    UInt16 *src = osd_gfx_buffer + y * XBUF_WIDTH;
    uint16_t *dst = pixels + y * screen_pitch;

    // osd_gfx_buffer already contains RGB565 values (see PAL macro in sprite.h)
    // So we can copy them directly.
    memcpy(dst, src,
           (io.screen_w < screen->w ? io.screen_w : screen->w) *
               sizeof(uint16_t));

    // DEBUG: Draw a rainbow strip on the far right to prove SDL is working
    if (screen->w > 10) {
      for (int x = screen->w - 10; x < screen->w; x++) {
        pixels[y * screen_pitch + x] = (y << 8) | (frame_count & 0xFF);
      }
    }
  }

  // Unlock surface if needed
  if (SDL_MUSTLOCK(screen)) {
    SDL_UnlockSurface(screen);
  }

  // Flip to display
  SDL_Flip(screen);
}

// Main put_image function (called by core)
void osd_gfx_put_image(void) { osd_gfx_put_image_normal(); }

// Set palette color
void osd_gfx_set_color(UInt16 index, UChar r, UChar g, UChar b) {
  // Input r, g, b are 6-bit (0-63) from canonical Hugo core (SetPalette).
  // Scale them for RGB565:
  // Red: 6 bits -> 5 bits
  // Green: 6 bits -> 6 bits
  // Blue: 6 bits -> 5 bits
  uint16_t r5 = r >> 1;
  uint16_t g6 = g;
  uint16_t b5 = b >> 1;

  osd_pal[index] = (r5 << 11) | (g6 << 5) | b5;
}

// Set message (for OSD text)
void osd_gfx_set_message(char *message) {
  printf("OSD Message: %s\\n", message);
}

// Save picture stub
UInt16 osd_gfx_savepict(void) {
  printf("Screenshot not implemented\\n");
  return 0xFFFF;
}
