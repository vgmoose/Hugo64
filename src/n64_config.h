/*
 * N64 Port Configuration Header
 *
 * This file contains N64-specific configuration and definitions
 * for the PC Engine emulator port using libdragon.
 */

#ifndef _N64_CONFIG_H
#define _N64_CONFIG_H

#include <libdragon.h>

/* Platform identification */
// defined by Makefile
// #define N64
// #define BIG_ENDIAN_SYSTEM

/* Memory configuration */
#define N64_REQUIRES_EXPANSION_PAK 1
#define N64_BASE_RAM_SIZE (4 * 1024 * 1024) /* 4MB */
#define N64_EXPANSION_RAM (4 * 1024 * 1024) /* 4MB */
#define N64_TOTAL_RAM (8 * 1024 * 1024)     /* 8MB with expansion */

/* Display configuration */
#define N64_SCREEN_WIDTH 320
#define N64_SCREEN_HEIGHT 240
#define N64_BIT_DEPTH 16 /* 16-bit color (RGB5551 or RGB565) */

/* Hugo Graphics Engine Configuration */
#ifdef HUGO_MAX_WIDTH
#undef HUGO_MAX_WIDTH
#endif
#define HUGO_MAX_WIDTH (536 + 32 + 32)

#ifdef HUGO_MAX_HEIGHT
#undef HUGO_MAX_HEIGHT
#endif
#define HUGO_MAX_HEIGHT (240 + 64 + 64)

/* Audio configuration */
#define N64_AUDIO_FREQUENCY 44100
#define N64_AUDIO_CHANNELS 2 /* Stereo */
#define N64_AUDIO_BUFFERS 8
#define N64_AUDIO_BUFFER_SIZE 1024

/* Performance settings */
#define N64_TARGET_FPS 60
#define N64_CPU_FREQ_MHZ 93.75

/* Feature flags for initial port */
#define N64_ENABLE_AUDIO 1
#define N64_ENABLE_VIDEO 1
#define N64_ENABLE_INPUT 1
#define N64_ENABLE_CDROM 0      /* Disabled for initial port */
#define N64_ENABLE_SAVESTATES 0 /* Disabled for initial port */
#define N64_ENABLE_MENU 0       /* Disabled for initial port */

/* Debug settings */
#define N64_DEBUG_ENABLED 0 /* Disabled for performance */
#define N64_SHOW_FPS 1
#define N64_VERBOSE_LOGGING 0

/* Endianness helpers for PC Engine (little-endian) to N64 (big-endian) */
#define SWAP16(x) ((((x) & 0xFF) << 8) | (((x) >> 8) & 0xFF))
#define SWAP32(x)                                                              \
  ((((x) & 0xFF) << 24) | (((x) & 0xFF00) << 8) | (((x) >> 8) & 0xFF00) |      \
   (((x) >> 24) & 0xFF))

/* Read 16-bit little-endian value on big-endian system */
#define READ_LE16(ptr) SWAP16(*(uint16_t *)(ptr))
#define READ_LE32(ptr) SWAP32(*(uint32_t *)(ptr))

/* Write 16-bit little-endian value on big-endian system */
#define WRITE_LE16(ptr, val) (*(uint16_t *)(ptr) = SWAP16(val))
#define WRITE_LE32(ptr, val) (*(uint32_t *)(ptr) = SWAP32(val))

/* Controller mapping */
typedef enum {
  N64_BTN_A = 0,
  N64_BTN_B,
  N64_BTN_Z,
  N64_BTN_START,
  N64_BTN_DPAD_UP,
  N64_BTN_DPAD_DOWN,
  N64_BTN_DPAD_LEFT,
  N64_BTN_DPAD_RIGHT,
  N64_BTN_L,
  N64_BTN_R,
  N64_BTN_C_UP,
  N64_BTN_C_DOWN,
  N64_BTN_C_LEFT,
  N64_BTN_C_RIGHT
} n64_button_t;

/* PC Engine button mapping to N64 */
typedef enum {
  PCE_BTN_I = 0,  /* Map to N64 B */
  PCE_BTN_II,     /* Map to N64 A */
  PCE_BTN_SELECT, /* Map to N64 Z */
  PCE_BTN_RUN,    /* Map to N64 START */
  PCE_BTN_UP,
  PCE_BTN_DOWN,
  PCE_BTN_LEFT,
  PCE_BTN_RIGHT,
  PCE_BTN_MAX
} pce_button_t;

/* ROM filesystem paths */
#define N64_ROM_PATH_PREFIX "rom:/"
#define N64_SYSCARD_PATH "rom://syscard.pce"
#define N64_ROM_DIR "rom://roms/"

/* Memory allocation helpers */
#define N64_MALLOC(size) malloc(size)
#define N64_FREE(ptr) free(ptr)
#define N64_CALLOC(n, size) calloc(n, size)

/* Timing helpers */
#define N64_TICKS_PER_SECOND 93750000 /* 93.75 MHz */
#define N64_CYCLES_PER_FRAME (N64_TICKS_PER_SECOND / N64_TARGET_FPS)

/* Optimization hints */
#ifdef __GNUC__
#define N64_INLINE static inline __attribute__((always_inline))
#define N64_LIKELY(x) __builtin_expect(!!(x), 1)
#define N64_UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
#define N64_INLINE static inline
#define N64_LIKELY(x) (x)
#define N64_UNLIKELY(x) (x)
#endif

/* Logging macros */
#if N64_DEBUG_ENABLED
#define N64_LOG(fmt, ...) debugf("[N64] " fmt "\n", ##__VA_ARGS__)
#else
#define N64_LOG(fmt, ...)                                                      \
  do {                                                                         \
  } while (0)
#endif

/* RDP-specific logging */
#define N64_RDP_LOG(fmt, ...) debugf("[N64-RDP] " fmt "\n", ##__VA_ARGS__)

#if N64_VERBOSE_LOGGING
#define N64_VERBOSE(fmt, ...) debugf("[N64-V] " fmt "\n", ##__VA_ARGS__)
#else
#define N64_VERBOSE(fmt, ...)                                                  \
  do {                                                                         \
  } while (0)
#endif

#define N64_ERROR(fmt, ...) debugf("[N64-ERROR] " fmt "\n", ##__VA_ARGS__)

#endif /* _N64_CONFIG_H */
