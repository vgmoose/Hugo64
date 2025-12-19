/*
 * Linux/Mac OSD Machine Layer
 * Based on original Hugo's osd_linux_sdl_machine.c
 */

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "pce.h"

// Graphics buffer (16-bit - contains palette indices in lower byte)
UInt16 *XBuf = NULL;
UInt16 *osd_gfx_buffer = NULL;

// Initialize machine/system
int osd_init_machine(void) {
  printf("OSD: Initializing machine (Linux mode)\\n");

  // Allocate graphics buffer (UInt16 per pixel for compatibility)
  const int buf_size = XBUF_WIDTH * XBUF_HEIGHT * sizeof(UInt16);
  XBuf = (UInt16 *)malloc(buf_size);
  if (!XBuf) {
    fprintf(stderr, "ERROR: Failed to allocate graphics buffer\\n");
    return 0;
  }

  memset(XBuf, 0, buf_size);

  // Set osd_gfx_buffer to skip borders (32 pixels left, 64 lines top)
  osd_gfx_buffer = XBuf + 32 + 64 * XBUF_WIDTH;

  printf("OSD: Graphics buffer allocated (%d bytes)\\n", buf_size);

  return 1;
}

// Shutdown machine/system
void osd_shut_machine(void) {
  printf("OSD: Shutting down machine\\n");

  if (XBuf) {
    free(XBuf);
    XBuf = NULL;
    osd_gfx_buffer = NULL;
  }
}

// Initialize paths
void osd_init_paths(int argc, char **argv) {
  printf("OSD: Initializing paths\\n");
  // Set up default paths if needed
}

// Input initialization
int osd_init_input(void) {
  printf("OSD: Initializing input\\n");
  return 0;
}

void osd_shutdown_input(void) { printf("OSD: Shutting down input\\n"); }

// Configuration stubs
void parse_INIfile(void) {
  // No-op
}

void parse_commandline(int argc, char **argv) {
  // No-op
}

// Rendering stub
void hugo_render_update(void) {
  extern void osd_gfx_put_image(void);
  osd_gfx_put_image();

  // Handle SDL events here since Run6502/exe_go is an infinite loop
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    if (event.type == SDL_QUIT) {
      exit(0);
    }
    if (event.type == SDL_KEYDOWN) {
      if (event.key.keysym.sym == SDLK_ESCAPE) {
        exit(0);
      }
    }
  }
}

// Sound reset
void ResetSound(void) {
  // No-op
}

// Keyboard stubs
void osd_keyboard_event(int joy_num, int key_id, int key_press) {
  // No-op
}

void osd_keyboard_reset(void) {
  // No-op
}

// PSP key update stub (called by sprite.c)
void psp_update_keys(void) {
  // No-op on Linux
}
