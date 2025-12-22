/*
 * N64 OSD Machine Layer
 *
 * Machine initialization and memory management for N64 port
 */

#include <libdragon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../n64_config.h"
#include "hard_pce.h"
#include "pce.h"

/* External references to hardware variables */
extern UChar *RAM;
extern UChar *WRAM;
extern UChar *VRAM;
extern UInt16 *SPRAM;
extern UChar *PCM;
extern UChar *cd_read_buffer;
extern UChar *cd_extra_mem;
extern UChar *cd_extra_super_mem;
extern UChar *ac_extra_mem;

/* Graphics buffer - allocated in osd_init_machine */
extern UInt16 *osd_gfx_buffer;

/* Palette - defined in osd_n64_gfx.c */
extern UInt16 osd_pal[512];
/* Palette (declared as UInt16 in sys_gfx.h) */

/* Sound update function pointers */
void (*update_sound[4])() = {NULL, NULL, NULL, NULL};

/*
 * Initialize the machine-specific hardware
 */
void osd_n64_machine_init(void) {
  N64_LOG("Initializing N64 machine layer...");

  /* Allocate PC Engine RAM (8KB) */
  RAM = (UChar *)N64_CALLOC(0x2000, sizeof(UChar));
  if (!RAM) {
    N64_ERROR("Failed to allocate RAM");
    return;
  }
  N64_LOG("Allocated 8KB RAM at %p", RAM);

  /* Allocate backup RAM (8KB) */
  WRAM = (UChar *)N64_CALLOC(0x2000, sizeof(UChar));
  if (!WRAM) {
    N64_ERROR("Failed to allocate WRAM");
    return;
  }
  N64_LOG("Allocated 8KB WRAM at %p", WRAM);

  /* Allocate VRAM (64KB) */
  VRAM = (UChar *)N64_CALLOC(0x10000, sizeof(UChar));
  if (!VRAM) {
    N64_ERROR("Failed to allocate VRAM");
    return;
  }
  N64_LOG("Allocated 64KB VRAM at %p", VRAM);

  /* Allocate Sprite RAM (512 bytes as 16-bit words) */
  SPRAM = (UInt16 *)N64_CALLOC(256, sizeof(UInt16));
  if (!SPRAM) {
    N64_ERROR("Failed to allocate SPRAM");
    return;
  }
  N64_LOG("Allocated 512B SPRAM at %p", SPRAM);

  /* Allocate ADPCM RAM (64KB) */
  PCM = (UChar *)N64_CALLOC(0x10000, sizeof(UChar));
  if (!PCM) {
    N64_ERROR("Failed to allocate PCM");
    return;
  }
  N64_LOG("Allocated 64KB PCM at %p", PCM);

#if N64_ENABLE_CDROM
  /* Allocate CD-ROM buffers */
  cd_read_buffer = (UChar *)N64_CALLOC(16384, sizeof(UChar));
  cd_extra_mem = (UChar *)N64_CALLOC(0x10000, sizeof(UChar));
  cd_extra_super_mem = (UChar *)N64_CALLOC(0x30000, sizeof(UChar));
  ac_extra_mem = (UChar *)N64_CALLOC(0x200000, sizeof(UChar));

  if (!cd_read_buffer || !cd_extra_mem || !cd_extra_super_mem ||
      !ac_extra_mem) {
    N64_ERROR("Failed to allocate CD-ROM buffers");
    return;
  }
  N64_LOG("Allocated CD-ROM buffers");
#else
  /* Stub CD-ROM buffers for now */
  cd_read_buffer = NULL;
  cd_extra_mem = NULL;
  cd_extra_super_mem = NULL;
  ac_extra_mem = NULL;
#endif

  N64_LOG("N64 machine layer initialized successfully");
}

/*
 * Cleanup machine-specific hardware
 */
void osd_n64_machine_cleanup(void) {
  N64_LOG("Cleaning up N64 machine layer...");

  if (RAM) {
    N64_FREE(RAM);
    RAM = NULL;
  }

  if (WRAM) {
    N64_FREE(WRAM);
    WRAM = NULL;
  }

  if (VRAM) {
    N64_FREE(VRAM);
    VRAM = NULL;
  }

  if (SPRAM) {
    N64_FREE(SPRAM);
    SPRAM = NULL;
  }

  if (PCM) {
    N64_FREE(PCM);
    PCM = NULL;
  }

#if N64_ENABLE_CDROM
  if (cd_read_buffer) {
    N64_FREE(cd_read_buffer);
    cd_read_buffer = NULL;
  }

  if (cd_extra_mem) {
    N64_FREE(cd_extra_mem);
    cd_extra_mem = NULL;
  }

  if (cd_extra_super_mem) {
    N64_FREE(cd_extra_super_mem);
    cd_extra_super_mem = NULL;
  }

  if (ac_extra_mem) {
    N64_FREE(ac_extra_mem);
    ac_extra_mem = NULL;
  }
#endif

  N64_LOG("N64 machine layer cleanup complete");
}

/*
 * Get system time in milliseconds
 */
UInt32 osd_n64_get_time_ms(void) { return get_ticks_ms(); }

/*
 * Delay for specified milliseconds
 */
void osd_n64_delay_ms(UInt32 ms) { wait_ms(ms); }

/*
 * Get random number
 */
UInt32 osd_n64_random(void) { return rand(); }

/*
 * OSD initialization functions called by hugo.c
 */
void osd_init_paths(int argc, char **argv) {
  /* N64: Paths are fixed (ROM filesystem) */
  N64_LOG("OSD: Paths initialized (N64 ROM filesystem)");
}

int osd_init_machine(void) {
  N64_LOG("OSD: Initializing machine...");
  osd_n64_machine_init();

  /* Allocate graphics buffer (PC Engine screen: 512x256 max) */
  /* Allocates as UInt16 (16-bit colors) */
  osd_gfx_buffer =
      (UInt16 *)N64_CALLOC(XBUF_WIDTH * XBUF_HEIGHT, sizeof(UInt16));
  if (!osd_gfx_buffer) {
    N64_ERROR("Failed to allocate graphics buffer");
    return 0;
  }
  N64_LOG("Allocated 16-bit graphics buffer at %p (%d x %d pixels)",
          osd_gfx_buffer, XBUF_WIDTH, XBUF_HEIGHT);

  return 1; /* Success */
}

void osd_shut_machine(void) {
  N64_LOG("OSD: Shutting down machine...");

  if (osd_gfx_buffer) {
    N64_FREE(osd_gfx_buffer);
    osd_gfx_buffer = NULL;
  }

  osd_n64_machine_cleanup();
}
