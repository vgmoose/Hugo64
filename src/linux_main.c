/*
 * Hugo PC Engine Emulator - Linux/Mac Main
 * Simple SDL-based frontend for the emulator core
 */

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "h6280.h"
#include "hard_pce.h"
#include "pce.h"

// Forward declarations from core
extern int CartLoad(char *name);
extern int InitPCE(void);
extern int ResetPCE(void);
extern int RunPCE(void);
extern void TrashPCE(void);
extern int initialisation(int argc, char **argv);
extern int osd_gfx_init(void);
extern void osd_gfx_shut_normal_mode(void);

// SDL screen
SDL_Surface *screen = NULL;

// Initialize SDL video
void init_video(void) {
  if (SDL_Init(SDL_INIT_VIDEO) < 0) {
    fprintf(stderr, "SDL_Init failed: %s\\n", SDL_GetError());
    exit(1);
  }

  // Create window (512x240 for PC Engine, 16-bit color)
  screen = SDL_SetVideoMode(512, 240, 16, SDL_SWSURFACE);
  if (!screen) {
    fprintf(stderr, "SDL_SetVideoMode failed: %s\\n", SDL_GetError());
    exit(1);
  }

  SDL_WM_SetCaption("Hugo PC Engine Emulator - Linux", NULL);
  printf("Video initialized: %dx%d, %d bpp\\n", screen->w, screen->h,
         screen->format->BitsPerPixel);
}

int main(int argc, char *argv[]) {
  printf("Hugo PC Engine Emulator - Linux/Mac Build\\n");
  printf("==========================================\\n\\n");

  if (argc < 2) {
    fprintf(stderr, "Usage: %s <rom_file.pce>\\n", argv[0]);
    return 1;
  }

  const char *rom_path = argv[1];
  printf("Loading ROM: %s\\n", rom_path);

  // Initialize emulator environment (must be first!)
  printf("Initializing emulator environment...\\n");
  if (initialisation(argc, argv) != 0) {
    fprintf(stderr, "Failed to initialize emulator environment\\n");
    return 1;
  }

  // Initialize video
  init_video();

  // Load ROM first (before InitPCE)
  printf("Loading ROM file...\\n");
  if (CartLoad((char *)rom_path) != 0) {
    fprintf(stderr, "Failed to load ROM: %s\\n", rom_path);
    SDL_Quit();
    return 1;
  }

  printf("ROM loaded successfully!\\n");

  // Initialize emulator core (after ROM is loaded)
  printf("Initializing emulator core...\\n");
  if (InitPCE() != 0) {
    fprintf(stderr, "Failed to initialize emulator\\n");
    SDL_Quit();
    return 1;
  }

  // Initialize graphics system (must be done before RunPCE)
  printf("Initializing OSD graphics...\\n");
  osd_gfx_init();

  printf("Starting emulation...\\n\\n");

  // Reset the system
  ResetPCE();

  // Run emulation (this is an infinite loop on most builds)
  RunPCE();

  printf("\\nEmulation stopped.\\n");

  // Cleanup
  TrashPCE();
  SDL_Quit();

  return 0;
}
