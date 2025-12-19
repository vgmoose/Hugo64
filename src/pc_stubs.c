/*
 * PC/Linux OSD layer for Hugo emulator
 * Based on upstream Hugo's osd_linux_sdl_machine.c and osd_sdl_gfx.c
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Graphics buffer dimensions (from gfx.h)
#define XBUF_WIDTH (320 + 64)
#define XBUF_HEIGHT (256 + 64)

// Graphics buffers - These are UChar* (8-bit), not uint16_t*
unsigned char *XBuf = NULL;           // Full buffer with borders
unsigned char *osd_gfx_buffer = NULL; // Points to visible area (skips borders)
uint16_t osd_pal[256];                // Palette (RGB565 format)

// Stub for PSP key updates
void psp_update_keys(void) {
  // No-op on PC
}

// OSD initialization with proper buffer allocation (matching upstream Hugo)
int osd_init_machine(void) {
  printf("OSD: Machine initialized (PC mode)\n");

  // Allocate full buffer (8-bit palette indices, not RGB!)
  XBuf = (unsigned char *)malloc(XBUF_WIDTH * XBUF_HEIGHT);
  if (!XBuf) {
    fprintf(stderr, "ERROR: Failed to allocate XBuf (%d x %d)\n", XBUF_WIDTH,
            XBUF_HEIGHT);
    return 0;
  }

  // Clear buffer
  memset(XBuf, 0, XBUF_WIDTH * XBUF_HEIGHT);

  // Set osd_gfx_buffer to skip the 32-pixel left border and 64-line top border
  // This matches upstream Hugo's behavior
  osd_gfx_buffer = XBuf + 32 + 64 * XBUF_WIDTH;

  printf("OSD: Allocated graphics buffer:\n");
  printf("  XBuf: %p (%d x %d = %d bytes)\n", (void *)XBuf, XBUF_WIDTH,
         XBUF_HEIGHT, XBUF_WIDTH * XBUF_HEIGHT);
  printf("  osd_gfx_buffer: %p (offset by %d bytes)\n", (void *)osd_gfx_buffer,
         32 + 64 * XBUF_WIDTH);

  return 1;
}

// OSD shutdown with cleanup
void osd_shut_machine(void) {
  printf("OSD: Machine shutdown (PC mode)\n");

  if (XBuf) {
    free(XBuf);
    XBuf = NULL;
    osd_gfx_buffer = NULL;
    printf("OSD: Graphics buffer freed\n");
  }
}

// Stub for OSD paths
void osd_init_paths(int argc, char **argv) {
  printf("OSD: Paths initialized (PC mode)\n");
}

// Stub for OSD input
int osd_init_input(void) {
  printf("OSD: Input initialized (PC mode)\n");
  return 0;
}

void osd_shutdown_input(void) { printf("OSD: Input shutdown (PC mode)\n"); }

// Stub for OSD sound
void osd_snd_init_sound(void) { printf("OSD: Sound initialized (PC mode)\n"); }

void osd_snd_trash_sound(void) { printf("OSD: Sound shutdown (PC mode)\n"); }

void osd_snd_set_volume(int volume) {
  // No-op on PC
}

// Stub for INI parsing
void parse_INIfile(void) {
  // No-op on PC
}

// Stub for command line parsing
void parse_commandline(int argc, char **argv) {
  // No-op on PC
}

// Stub for rendering updates
void hugo_render_update(void) {
  // No-op on PC
}

// Stub for sound reset
void ResetSound(void) {
  // No-op on PC
}

/* ===== CD-ROM Stubs (based on N64 osd_n64_cd.c) ===== */

/* CD-ROM sector address stub */
unsigned char pce_cd_sectoraddy[4] = {0, 0, 0, 0};

/* CD-ROM system path */
char cdsystem_path[256] = "";

/* CD-ROM function stubs */
int osd_cd_read(void) { return 0; }
int osd_cd_status(void) { return 0; }
int osd_cd_init(void) { return 0; }
int osd_cd_pause(void) { return 0; }
int osd_cd_resume(void) { return 0; }
int osd_cd_length(void) { return 0; }
int osd_cd_nb_tracks(void) { return 0; }
int osd_cd_play_audio_range(int start, int end) { return 0; }
int osd_cd_stop_audio(void) { return 0; }
int osd_cd_track_info(int track, int *start, int *end) { return 0; }
int osd_cd_play_audio_track(int track) { return 0; }
int osd_cd_subchannel_info(void *info) { return 0; }

/* HCD (HuCard/CD) function stubs */
int fill_HCD_info(void) { return 0; }
int read_sector_HCD(void) { return 0; }
int HCD_pause_playing(void) { return 0; }
int HCD_play_track(int track) { return 0; }
int HCD_first_track(void) { return 1; }
int HCD_last_track(void) { return 1; }

/* PC Engine CD handle functions */
int pce_cd_handle_write_1800(unsigned char value) { return 0; }
int pce_cd_handle_read_1800(void) { return 0; }

/* Keyboard stubs */
void osd_keyboard_event(int joy_num, int key_id, int key_press) {
  // No-op on PC
}

void osd_keyboard_reset(void) {
  // No-op on PC
}
