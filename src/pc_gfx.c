/*
 * PC/Linux OSD Graphics Layer
 * Based on upstream Hugo's osd_sdl_gfx.c
 */

#include <SDL/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// From pc_stubs.c
extern unsigned char *osd_gfx_buffer;
extern uint16_t osd_pal[256];

// Graphics dimensions
#define XBUF_WIDTH (320 + 64)
#define WIDTH 320
#define HEIGHT 240

// SDL screen
extern SDL_Surface *screen;

// Forward declarations
void osd_gfx_init(void);
void osd_gfx_init_normal_mode(void);
void osd_gfx_put_image_normal(void);
void osd_gfx_shut_normal_mode(void);

// Graphics driver structure (required by the core)
typedef struct {
  void (*init)(void);
  void (*init_mode)(void);
  void (*put_image)(void);
  void (*shut_mode)(void);
} osd_gfx_driver;

// Define the graphics driver list (required by core emulator)
osd_gfx_driver osd_gfx_driver_list[] = {
    {osd_gfx_init, osd_gfx_init_normal_mode, osd_gfx_put_image_normal,
     osd_gfx_shut_normal_mode},
    {osd_gfx_init, osd_gfx_init_normal_mode, osd_gfx_put_image_normal,
     osd_gfx_shut_normal_mode},
    {osd_gfx_init, osd_gfx_init_normal_mode, osd_gfx_put_image_normal,
     osd_gfx_shut_normal_mode}};

// Stub functions
void osd_gfx_init(void) { printf("osd_gfx_init called\n"); }

void osd_gfx_init_normal_mode(void) {
  printf("osd_gfx_init_normal_mode called\n");
}

void osd_gfx_shut_normal_mode(void) {
  printf("osd_gfx_shut_normal_mode called\n");
}

// Render the graphics buffer to SDL screen
// Based on upstream Hugo's osd_gfx_put_image_normal()
void osd_gfx_put_image_normal(void) {
  static int frame_count = 0;
  static int first_render = 1;

  if (!screen || !osd_gfx_buffer) {
    if (first_render) {
      printf("ERROR: screen=%p, osd_gfx_buffer=%p\n", (void *)screen,
             (void *)osd_gfx_buffer);
      first_render = 0;
    }
    return;
  }

  if (first_render) {
    printf("First render: screen=%dx%d, format=%d, pitch=%d\n", screen->w,
           screen->h, screen->format->BitsPerPixel, screen->pitch);
    // Sample first few pixels from buffer
    printf("Buffer sample: [0]=%d, [1]=%d, [2]=%d\n", osd_gfx_buffer[0],
           osd_gfx_buffer[1], osd_gfx_buffer[2]);
    printf("Palette sample: [0]=0x%04X, [1]=0x%04X\n", osd_pal[0], osd_pal[1]);
    first_render = 0;
  }

  // Lock surface if needed
  if (SDL_MUSTLOCK(screen)) {
    if (SDL_LockSurface(screen) < 0) {
      return;
    }
  }

  // Copy each scanline from the graphics buffer to the screen
  // The buffer contains 8-bit palette indices
  // We need to convert them to RGB using the palette
  uint16_t *pixels = (uint16_t *)screen->pixels;
  int screen_pitch =
      screen->pitch / 2; // pitch is in bytes, we need uint16_t count

  for (int y = 0; y < HEIGHT && y < screen->h; y++) {
    unsigned char *src = osd_gfx_buffer + y * XBUF_WIDTH;
    uint16_t *dst = pixels + y * screen_pitch;

    for (int x = 0; x < WIDTH && x < screen->w; x++) {
      // Look up palette color for this pixel
      unsigned char index = src[x];
      dst[x] = osd_pal[index];
    }
  }

  // Unlock surface if needed
  if (SDL_MUSTLOCK(screen)) {
    SDL_UnlockSurface(screen);
  }

  // Flip to display
  SDL_Flip(screen);

  frame_count++;
  if (frame_count % 60 == 0) {
    printf("Rendered %d frames\n", frame_count);
  }
}

// Stub - called by the emulator core
void osd_gfx_put_image(void) { osd_gfx_put_image_normal(); }

// Palette setting function
void osd_gfx_set_color(int index, int r, int g, int b) {
  // Store in palette (RGB565 format)
  osd_pal[index] = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
  
  // Debug: Print first few palette entries
  static int palette_set_count = 0;
  if (palette_set_count < 5) {
    printf("Palette[%d] = RGB(%d,%d,%d) -> 0x%04X\n", index, r, g, b, osd_pal[index]);
    palette_set_count++;
  }
}

void osd_gfx_set_message(const char *message) {
    printf("OSD Message: %s\n", message);
}
