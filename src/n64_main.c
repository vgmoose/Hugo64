/*
 * N64 Main Entry Point
 *
 * Main entry point for the PC Engine emulator on Nintendo 64
 * using libdragon SDK.
 */

#include <libdragon.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/gfx.h"
#include "core/h6280.h"
#include "core/hard_pce.h"
#include "core/n64/osd_n64_gfx.h"
#include "core/pce.h"
#include "core/sound.h"
#include "libcart/cart.h"
#include "n64_config.h"
#include "n64_debug_helpers.h"

/* Forward declarations for CartLoadBuffer */
extern SInt32 CartLoadBuffer(char *buffer, size_t size);

/* Forward declarations for frame execution */
extern UInt32 cycles;
extern UChar Loop6502(void);
extern void ResetSound(void);
extern int osd_gfx_init_normal_mode(void);

/* Global state */
static display_context_t disp = 0;
static bool emulator_running = false;
static bool rom_loaded = false;
UChar *n64_page_ptr_cache[8]; /* Global page pointer cache for fast CPU fetch */

/* Forward declarations */
static int n64_init_system(void);
static void n64_shutdown_system(void);
static int n64_load_rom(const char *rom_path);
static int n64_load_plugin_rom(void);
static void n64_main_loop(void);
static void n64_handle_input(void);
static void n64_update_display(void);

#define __get_buffer(disp) ((disp)->buffer)

int main(void) {
  /* Initialize debug console FIRST (before any N64_LOG calls) */
  debug_init_isviewer();
  debug_init_usblog();

  N64_LOG("PC Engine Emulator for N64 - Starting...");

  /* Initialize N64 systems */
  if (n64_init_system() != 0) {
    N64_ERROR("Failed to initialize N64 systems");
    return 1;
  }

  /* Load ROM (check flashcart plugin mode first) */
  N64_LOG("Loading ROM...");
  if (n64_load_plugin_rom() == 0) {
    N64_LOG("ROM loaded from flashcart menu");
    rom_loaded = true;
  } else {
    const char *default_rom = "rom://target.pce";
    if (n64_load_rom(default_rom) != 0) {
      N64_ERROR("Failed to load ROM: %s", default_rom);
      n64_shutdown_system();
      return 1;
    }
    N64_LOG("ROM loaded successfully from DFS");
    rom_loaded = true;
  }

  /* Initialize OSD machine layer (allocates buffers) */
  N64_LOG("Initializing OSD machine layer...");
  extern int osd_init_machine(void);
  if (!osd_init_machine()) {
    N64_ERROR("Failed to initialize OSD machine layer");
    n64_shutdown_system();
    return 1;
  }

  /* Initialize emulator core (needs ROM to be loaded) */
  N64_LOG("Initializing emulator core...");
  if (InitPCE() != 0) {
    N64_ERROR("Failed to initialize PC Engine emulator");
    n64_shutdown_system();
    return 1;
  }

#if N64_ENABLE_AUDIO
  /* Initialize audio via OSD layer - MUST HAPPEN AFTER InitPCE() */
  N64_LOG("Initializing audio system...");
  extern int osd_n64_sound_init(void);
  osd_n64_sound_init();
#endif

  /* Initialize graphics system (sets up palette) */
  N64_LOG("Initializing graphics system...");
  extern int osd_gfx_init(void);
  if (osd_gfx_init() == 0) {
    N64_ERROR("Failed to initialize graphics system");
    n64_shutdown_system();
    return 1;
  }

  /* Initializes joypad to all buttons released BEFORE reset */
  /* NOTE: The emulator XORs joypad values with 0xFF when reading
   * (hard_pce.c:450) */
  /* So 0x00 stored becomes 0xFF read (all released), 0xFF stored becomes 0x00
   * read (all pressed) */
  N64_LOG("Initializing joypad state...");
  for (int i = 0; i < 5; i++) {
    io.JOY[i] = 0x00; /* Will be XOR'd to 0xFF (all released) when read */
  }
  N64_LOG(
      "Joypad initialized: io.JOY[0]=0x%02x (will read as 0x%02x after XOR)",
      io.JOY[0], io.JOY[0] ^ 0xFF);

  /* Reset the emulator */
  N64_LOG("Resetting emulator...");
  ResetPCE();

  /* Log VDC configuration after reset */
  N64_LOG("=== VDC Configuration After Reset ===");
  N64_LOG("Screen size: %dx%d pixels", io.screen_w, io.screen_h);
  N64_LOG("Background size: %dx%d tiles", io.bg_w, io.bg_h);
  N64_LOG("MWR (Memory Width): 0x%04x", io.VDC[MWR].W);
  N64_LOG("BXR (X Scroll): 0x%04x", io.VDC[BXR].W);
  N64_LOG("BYR (Y Scroll): 0x%04x", io.VDC[BYR].W);
  N64_LOG("CR (Control): 0x%04x", io.VDC[CR].W);

  /* Check BAT base - should be at VRAM word address $1000 */
  UInt16 *bat_start = ((UInt16 *)VRAM) + 0x1000;
  N64_LOG("BAT location: VRAM word offset 0x1000 (byte 0x%04x)", 0x1000 * 2);
  N64_LOG("First BAT entries: [0]=0x%04x [1]=0x%04x [2]=0x%04x [32]=0x%04x",
          bat_start[0], bat_start[1], bat_start[2], bat_start[32]);
  N64_LOG("=====================================");

  /* Main emulation loop */
  N64_LOG("Starting emulation loop...");
  emulator_running = true;
  n64_main_loop();

  /* Cleanup */
  N64_LOG("Shutting down...");
  TrashPCE();
  n64_shutdown_system();

  return 0;
}

/*
 * Initialize N64 subsystems
 */
static int n64_init_system(void) {
  N64_LOG("Initializing N64 subsystems...");

  /* Check for expansion pak */
  if (get_memory_size() < N64_TOTAL_RAM) {
    N64_ERROR("Expansion Pak required! (Found %d MB, need 8 MB)",
              get_memory_size() / (1024 * 1024));
    return -1;
  }
  N64_LOG("Expansion Pak detected (8MB RAM available)");

  /* Initialize display */
  N64_LOG("Initializing display (%dx%d, %d-bit)...", N64_SCREEN_WIDTH,
          N64_SCREEN_HEIGHT, N64_BIT_DEPTH);
  display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE,
               ANTIALIAS_RESAMPLE);

  /* Initialize controller */
  N64_LOG("Initializing controller...");
  joypad_init();

#if 0
  /* Initialize audio via OSD layer */
  extern int osd_n64_sound_init(void);
  osd_n64_sound_init();
#endif

  /* Initialize timer */
  timer_init();

  /* Initialize filesystem */
  N64_LOG("Initializing DFS (Dragon File System)...");
  dfs_init(DFS_DEFAULT_LOCATION);

  N64_LOG("N64 subsystems initialized successfully");
  return 0;
}

/*
 * Shutdown N64 subsystems
 */
static void n64_shutdown_system(void) {
  N64_LOG("Shutting down N64 subsystems...");

#if N64_ENABLE_AUDIO
  extern void osd_n64_sound_shutdown(void);
  osd_n64_sound_shutdown();
#endif

  display_close();

  N64_LOG("Shutdown complete");
}

/*
 * Load a ROM file
 */
static int n64_load_rom(const char *rom_path) {
  FILE *fp;
  long file_size;

  N64_LOG("Opening ROM: %s", rom_path);

  fp = fopen(rom_path, "rb");
  if (!fp) {
    N64_ERROR("Could not open ROM file: %s", rom_path);
    return -1;
  }

  /* Get file size */
  fseek(fp, 0, SEEK_END);
  file_size = ftell(fp);
  fseek(fp, 0, SEEK_SET);

  N64_LOG("ROM size: %ld bytes", file_size);

  /* Load the ROM using the core's CartLoad function */
  fclose(fp);

  /* CartLoad expects a filename, so we pass the path */
  /* Note: This may need adjustment based on how CartLoad handles paths */
  if (CartLoad((char *)rom_path) != 0) {
    N64_ERROR("CartLoad failed");
    return -1;
  }

  return 0;
}

/*
 * Check if a ROM was loaded into memory by a flashcart menu
 */
static int n64_load_plugin_rom(void) {
  /* Initialize flashcart access */
  cart_init();
  if (cart_type == CART_NULL) {
    return -1;
  }

  /* Typical ROM offset for loaders is 2MB (0x200000) */
  /* ROM space starts at 0xB0000000 (standard) or 0x10000000 (SC64/64drive) */
  uint32_t rom_addr =
      (cart_type == CART_CI || cart_type == CART_SC) ? 0x10200000 : 0xB0200000;

  /* Check if there's non-empty data at the start */
  uint32_t test = io_read(rom_addr);
  if (test == 0xFFFFFFFF || test == 0x00000000) {
    return -1;
  }

  N64_LOG("Flashcart ROM detected at 0x%08lX (Type: %d)", rom_addr, cart_type);

  /* Attempt to load up to 4MB, which is the standard max PCE ROM size. */
  size_t size = 4 * 1024 * 1024;
  uint8_t *buf = malloc(size);
  if (!buf) {
    N64_ERROR("Failed to allocate 4MB for flashcart ROM buffer!");
    return -1;
  }

  /* Copy the ROM from cart space to RAM */
  N64_LOG("Copying 4MB ROM from flashcart...");
  dma_read(buf, rom_addr, size);

  /* Pass the buffer to the core */
  if (CartLoadBuffer((char *)buf, size) != 0) {
    N64_ERROR("CartLoadBuffer failed for plugin ROM");
    free(buf);
    return -1;
  }

  return 0;
}

/*
 * Run emulator for ONE FRAME (263 scanlines)
 *
 * This executes the actual CPU emulation loop, running instructions
 * until we've completed one full frame (263 scanlines).
 *
 * This is based on exe_go() from h6280.c, but modified to run for
 * exactly one frame instead of infinitely.
 */

/* Global for opcode caching */
static UChar *n64_cached_page_ptr = NULL;
static int n64_cached_page_idx = -1;

/* Helper functions from h6280.c - needed by instruction implementations */
static inline UChar imm_operand(UInt16 addr) {
  int memreg = addr >> 13;
  if (__builtin_expect(memreg == n64_cached_page_idx, 1)) {
    return n64_cached_page_ptr[addr];
  }
  return PageR[memreg][addr];
}

static inline UChar get_8bit_addr(UInt16 addr) {
  /* Fast path: zero page, stack and user RAM (0x2000-0x3FFF) are always
   * in the 8KB RAM buffer */
  if (__builtin_expect((addr & 0xE000) == 0x2000, 1)) {
    return RAM[addr & 0x1FFF];
  }
  int memreg = addr >> 13;
  if (PageR[memreg] == IOAREA)
    return (IO_read(addr));
  else if (__builtin_expect(memreg == n64_cached_page_idx, 0)) {
    return n64_cached_page_ptr[addr];
  }
  return PageR[memreg][addr];
}

static inline void put_8bit_addr(UInt16 addr, UChar byte) {
  /* Fast path: zero page, stack and user RAM (0x2000-0x3FFF) are always
   * in the 8KB RAM buffer */
  if (__builtin_expect((addr & 0xE000) == 0x2000, 1)) {
    RAM[addr & 0x1FFF] = byte;
    return;
  }
  register unsigned int memreg = addr >> 13;
  if (PageW[memreg] == IOAREA) {
    IO_write(addr, byte);
  } else {
    PageW[memreg][addr] = byte;
  }
}

static inline UInt16 get_16bit_addr(UInt16 addr) {
  register unsigned int memreg = addr >> 13;
  UInt16 ret_16bit = (UChar)PageR[memreg][addr];
  memreg = (++addr) >> 13;
  ret_16bit += (UInt16)((UChar)PageR[memreg][addr] << 8);
  return (ret_16bit);
}

static inline UChar get_8bit_zp(UChar zp_addr) {
  return ((UChar) * (zp_base + zp_addr));
}

static inline UInt16 get_16bit_zp(UChar zp_addr) {
  UInt16 n = *(zp_base + zp_addr);
  n += (*(zp_base + (UChar)(zp_addr + 1)) << 8);
  return (n);
}

static inline void put_8bit_zp(UChar zp_addr, UChar byte) {
  *(zp_base + zp_addr) = byte;
}

static inline void push_8bit(UChar byte) { *(sp_base + reg_s--) = byte; }

static inline UChar pull_8bit(void) { return ((UChar) * (sp_base + ++reg_s)); }

static inline void push_16bit(UInt16 addr) {
  *(sp_base + reg_s--) = (UChar)(addr >> 8);
  *(sp_base + reg_s--) = (UChar)(addr & 0xFF);
  return;
}

static inline UInt16 pull_16bit(void) {
  UInt16 n = (UChar) * (sp_base + ++reg_s);
  n += (UInt16)(((UChar) * (sp_base + ++reg_s)) << 8);
  return (n);
}

/* Addressing modes */
#define abs_operand(x) get_8bit_addr(get_16bit_addr(x))
#define absx_operand(x) get_8bit_addr(get_16bit_addr(x) + reg_x)
#define absy_operand(x) get_8bit_addr(get_16bit_addr(x) + reg_y)
#define zp_operand(x) get_8bit_zp(imm_operand(x))
#define zpx_operand(x) get_8bit_zp(imm_operand(x) + reg_x)
#define zpy_operand(x) get_8bit_zp(imm_operand(x) + reg_y)
#define zpind_operand(x) get_8bit_addr(get_16bit_zp(imm_operand(x)))
#define zpindx_operand(x) get_8bit_addr(get_16bit_zp(imm_operand(x) + reg_x))
#define zpindy_operand(x) get_8bit_addr(get_16bit_zp(imm_operand(x)) + reg_y)

/* Flag check */
extern UChar flnz_list[256];
#define chk_flnz_8bit(x)                                                       \
  reg_p = ((reg_p & (~(FL_N | FL_T | FL_Z))) | flnz_list[x]);

/* Breakpoint handlers - stubbed for N64 */
static inline void handle_bp0(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp1(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp2(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp3(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp4(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp5(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp6(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp7(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp8(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp9(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp10(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp11(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp12(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp13(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp14(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bp15(void) {
  reg_pc += 2;
  cycles += 2;
}
static inline void handle_bios(void) {
  reg_pc += 3;
  cycles += 17;
}

/* Interrupt handler - from h6280.c */
static void Int6502(UChar Type) {
  UInt16 J = 0;

  /* Debug helper for interrupt tracking */
  debug_interrupt(Type);

#ifdef N64
  static int int_count = 0;
  if (int_count < 20) {
    N64_LOG("Int6502 called: Type=%d, PC=0x%04x, P=0x%02x, FL_I=%d", Type,
            reg_pc, reg_p, (reg_p & FL_I) ? 1 : 0);
    int_count++;
  }
#endif

  if ((Type == INT_NMI) || (!(reg_p & FL_I))) {
    cycles += 7;
    push_16bit(reg_pc);
    push_8bit(reg_p);
    reg_p = (reg_p & ~FL_D);

    if (Type == INT_NMI) {
      J = VEC_NMI;
    } else {
      reg_p |= FL_I;

      switch (Type) {
      case INT_IRQ:
        J = VEC_IRQ;
        break;

      case INT_IRQ2:
        J = VEC_IRQ2;
        break;

      case INT_TIMER:
        J = VEC_TIMER;
        break;
      }
    }
    reg_pc = get_16bit_addr((UInt16)J);

#ifdef N64
    if (int_count <= 20) {
      N64_LOG("  -> Jumping to vector: J=0x%04x, new_PC=0x%04x", J, reg_pc);
    }
#endif
  }
#ifdef N64
  else if (int_count < 20) {
    N64_LOG("  -> Interrupt BLOCKED (FL_I set)");
  }
#endif
}

/* Include the instruction function implementations directly for inlining */
#define static static inline __attribute__((always_inline))
#include "core/h6280-func.c"
#undef static

static void n64_run_one_frame(void) {
  /* __label__ MUST be the very first thing in the function */
  __label__ lab_0x0, lab_0x1, lab_0x2, lab_0x3, lab_0x4, lab_0x5, lab_0x6,
      lab_0x7, lab_0x8, lab_0x9, lab_0xa, lab_0xb, lab_0xc, lab_0xd, lab_0xe,
      lab_0xf, lab_0x10, lab_0x11, lab_0x12, lab_0x13, lab_0x14, lab_0x15,
      lab_0x16, lab_0x17, lab_0x18, lab_0x19, lab_0x1a, lab_0x1b, lab_0x1c,
      lab_0x1d, lab_0x1e, lab_0x1f, lab_0x20, lab_0x21, lab_0x22, lab_0x23,
      lab_0x24, lab_0x25, lab_0x26, lab_0x27, lab_0x28, lab_0x29, lab_0x2a,
      lab_0x2b, lab_0x2c, lab_0x2d, lab_0x2e, lab_0x2f, lab_0x30, lab_0x31,
      lab_0x32, lab_0x33, lab_0x34, lab_0x35, lab_0x36, lab_0x37, lab_0x38,
      lab_0x39, lab_0x3a, lab_0x3b, lab_0x3c, lab_0x3d, lab_0x3e, lab_0x3f,
      lab_0x40, lab_0x41, lab_0x42, lab_0x43, lab_0x44, lab_0x45, lab_0x46,
      lab_0x47, lab_0x48, lab_0x49, lab_0x4a, lab_0x4b, lab_0x4c, lab_0x4d,
      lab_0x4e, lab_0x4f, lab_0x50, lab_0x51, lab_0x52, lab_0x53, lab_0x54,
      lab_0x55, lab_0x56, lab_0x57, lab_0x58, lab_0x59, lab_0x5a, lab_0x5b,
      lab_0x5c, lab_0x5d, lab_0x5e, lab_0x5f, lab_0x60, lab_0x61, lab_0x62,
      lab_0x63, lab_0x64, lab_0x65, lab_0x66, lab_0x67, lab_0x68, lab_0x69,
      lab_0x6a, lab_0x6b, lab_0x6c, lab_0x6d, lab_0x6e, lab_0x6f, lab_0x70,
      lab_0x71, lab_0x72, lab_0x73, lab_0x74, lab_0x75, lab_0x76, lab_0x77,
      lab_0x78, lab_0x79, lab_0x7a, lab_0x7b, lab_0x7c, lab_0x7d, lab_0x7e,
      lab_0x7f, lab_0x80, lab_0x81, lab_0x82, lab_0x83, lab_0x84, lab_0x85,
      lab_0x86, lab_0x87, lab_0x88, lab_0x89, lab_0x8a, lab_0x8b, lab_0x8c,
      lab_0x8d, lab_0x8e, lab_0x8f, lab_0x90, lab_0x91, lab_0x92, lab_0x93,
      lab_0x94, lab_0x95, lab_0x96, lab_0x97, lab_0x98, lab_0x99, lab_0x9a,
      lab_0x9b, lab_0x9c, lab_0x9d, lab_0x9e, lab_0x9f, lab_0xa0, lab_0xa1,
      lab_0xa2, lab_0xa3, lab_0xa4, lab_0xa5, lab_0xa6, lab_0xa7, lab_0xa8,
      lab_0xa9, lab_0xaa, lab_0xab, lab_0xac, lab_0xad, lab_0xae, lab_0xaf,
      lab_0xb0, lab_0xb1, lab_0xb2, lab_0xb3, lab_0xb4, lab_0xb5, lab_0xb6,
      lab_0xb7, lab_0xb8, lab_0xb9, lab_0xba, lab_0xbb, lab_0xbc, lab_0xbd,
      lab_0xbe, lab_0xbf, lab_0xc0, lab_0xc1, lab_0xc2, lab_0xc3, lab_0xc4,
      lab_0xc5, lab_0xc6, lab_0xc7, lab_0xc8, lab_0xc9, lab_0xca, lab_0xcb,
      lab_0xcc, lab_0xcd, lab_0xce, lab_0xcf, lab_0xd0, lab_0xd1, lab_0xd2,
      lab_0xd3, lab_0xd4, lab_0xd5, lab_0xd6, lab_0xd7, lab_0xd8, lab_0xd9,
      lab_0xda, lab_0xdb, lab_0xdc, lab_0xdd, lab_0xde, lab_0xdf, lab_0xe0,
      lab_0xe1, lab_0xe2, lab_0xe3, lab_0xe4, lab_0xe5, lab_0xe6, lab_0xe7,
      lab_0xe8, lab_0xe9, lab_0xea, lab_0xeb, lab_0xec, lab_0xed, lab_0xee,
      lab_0xef, lab_0xf0, lab_0xf1, lab_0xf2, lab_0xf3, lab_0xf4, lab_0xf5,
      lab_0xf6, lab_0xf7, lab_0xf8, lab_0xf9, lab_0xfa, lab_0xfb, lab_0xfc,
      lab_0xfd, lab_0xfe, lab_0xff;

  /* Now declare variables */
  UChar I;
  UChar codop;
  UInt16 CycleNew = 0;
  extern int V_HSYNC; /* Cycles per scanline, from h6280.c */
  int frame_complete = 0;

  /* scanline is a macro that expands to (*p_scanline), so we need p_scanline */
  extern UInt32 *p_scanline; /* From gfx.c */

  static const void *const a_jump_table[256] = {
      &&lab_0x0,  &&lab_0x1,  &&lab_0x2,  &&lab_0x3,  &&lab_0x4,  &&lab_0x5,
      &&lab_0x6,  &&lab_0x7,  &&lab_0x8,  &&lab_0x9,  &&lab_0xa,  &&lab_0xb,
      &&lab_0xc,  &&lab_0xd,  &&lab_0xe,  &&lab_0xf,  &&lab_0x10, &&lab_0x11,
      &&lab_0x12, &&lab_0x13, &&lab_0x14, &&lab_0x15, &&lab_0x16, &&lab_0x17,
      &&lab_0x18, &&lab_0x19, &&lab_0x1a, &&lab_0x1b, &&lab_0x1c, &&lab_0x1d,
      &&lab_0x1e, &&lab_0x1f, &&lab_0x20, &&lab_0x21, &&lab_0x22, &&lab_0x23,
      &&lab_0x24, &&lab_0x25, &&lab_0x26, &&lab_0x27, &&lab_0x28, &&lab_0x29,
      &&lab_0x2a, &&lab_0x2b, &&lab_0x2c, &&lab_0x2d, &&lab_0x2e, &&lab_0x2f,
      &&lab_0x30, &&lab_0x31, &&lab_0x32, &&lab_0x33, &&lab_0x34, &&lab_0x35,
      &&lab_0x36, &&lab_0x37, &&lab_0x38, &&lab_0x39, &&lab_0x3a, &&lab_0x3b,
      &&lab_0x3c, &&lab_0x3d, &&lab_0x3e, &&lab_0x3f, &&lab_0x40, &&lab_0x41,
      &&lab_0x42, &&lab_0x43, &&lab_0x44, &&lab_0x45, &&lab_0x46, &&lab_0x47,
      &&lab_0x48, &&lab_0x49, &&lab_0x4a, &&lab_0x4b, &&lab_0x4c, &&lab_0x4d,
      &&lab_0x4e, &&lab_0x4f, &&lab_0x50, &&lab_0x51, &&lab_0x52, &&lab_0x53,
      &&lab_0x54, &&lab_0x55, &&lab_0x56, &&lab_0x57, &&lab_0x58, &&lab_0x59,
      &&lab_0x5a, &&lab_0x5b, &&lab_0x5c, &&lab_0x5d, &&lab_0x5e, &&lab_0x5f,
      &&lab_0x60, &&lab_0x61, &&lab_0x62, &&lab_0x63, &&lab_0x64, &&lab_0x65,
      &&lab_0x66, &&lab_0x67, &&lab_0x68, &&lab_0x69, &&lab_0x6a, &&lab_0x6b,
      &&lab_0x6c, &&lab_0x6d, &&lab_0x6e, &&lab_0x6f, &&lab_0x70, &&lab_0x71,
      &&lab_0x72, &&lab_0x73, &&lab_0x74, &&lab_0x75, &&lab_0x76, &&lab_0x77,
      &&lab_0x78, &&lab_0x79, &&lab_0x7a, &&lab_0x7b, &&lab_0x7c, &&lab_0x7d,
      &&lab_0x7e, &&lab_0x7f, &&lab_0x80, &&lab_0x81, &&lab_0x82, &&lab_0x83,
      &&lab_0x84, &&lab_0x85, &&lab_0x86, &&lab_0x87, &&lab_0x88, &&lab_0x89,
      &&lab_0x8a, &&lab_0x8b, &&lab_0x8c, &&lab_0x8d, &&lab_0x8e, &&lab_0x8f,
      &&lab_0x90, &&lab_0x91, &&lab_0x92, &&lab_0x93, &&lab_0x94, &&lab_0x95,
      &&lab_0x96, &&lab_0x97, &&lab_0x98, &&lab_0x99, &&lab_0x9a, &&lab_0x9b,
      &&lab_0x9c, &&lab_0x9d, &&lab_0x9e, &&lab_0x9f, &&lab_0xa0, &&lab_0xa1,
      &&lab_0xa2, &&lab_0xa3, &&lab_0xa4, &&lab_0xa5, &&lab_0xa6, &&lab_0xa7,
      &&lab_0xa8, &&lab_0xa9, &&lab_0xaa, &&lab_0xab, &&lab_0xac, &&lab_0xad,
      &&lab_0xae, &&lab_0xaf, &&lab_0xb0, &&lab_0xb1, &&lab_0xb2, &&lab_0xb3,
      &&lab_0xb4, &&lab_0xb5, &&lab_0xb6, &&lab_0xb7, &&lab_0xb8, &&lab_0xb9,
      &&lab_0xba, &&lab_0xbb, &&lab_0xbc, &&lab_0xbd, &&lab_0xbe, &&lab_0xbf,
      &&lab_0xc0, &&lab_0xc1, &&lab_0xc2, &&lab_0xc3, &&lab_0xc4, &&lab_0xc5,
      &&lab_0xc6, &&lab_0xc7, &&lab_0xc8, &&lab_0xc9, &&lab_0xca, &&lab_0xcb,
      &&lab_0xcc, &&lab_0xcd, &&lab_0xce, &&lab_0xcf, &&lab_0xd0, &&lab_0xd1,
      &&lab_0xd2, &&lab_0xd3, &&lab_0xd4, &&lab_0xd5, &&lab_0xd6, &&lab_0xd7,
      &&lab_0xd8, &&lab_0xd9, &&lab_0xda, &&lab_0xdb, &&lab_0xdc, &&lab_0xdd,
      &&lab_0xde, &&lab_0xdf, &&lab_0xe0, &&lab_0xe1, &&lab_0xe2, &&lab_0xe3,
      &&lab_0xe4, &&lab_0xe5, &&lab_0xe6, &&lab_0xe7, &&lab_0xe8, &&lab_0xe9,
      &&lab_0xea, &&lab_0xeb, &&lab_0xec, &&lab_0xed, &&lab_0xee, &&lab_0xef,
      &&lab_0xf0, &&lab_0xf1, &&lab_0xf2, &&lab_0xf3, &&lab_0xf4, &&lab_0xf5,
      &&lab_0xf6, &&lab_0xf7, &&lab_0xf8, &&lab_0xf9, &&lab_0xfa, &&lab_0xfb,
      &&lab_0xfc, &&lab_0xfd, &&lab_0xfe, &&lab_0xff};

  /* Jump to the beginning of the execution loop */
  register UChar *n64_code_ptr = n64_page_ptr_cache[reg_pc >> 13];
  register int n64_code_idx = reg_pc >> 13;

#undef NEXT
#define NEXT                                                                   \
  do {                                                                         \
    if (__builtin_expect(cycles < V_HSYNC, 1)) {                               \
      register int next_page = reg_pc >> 13;                                   \
      if (__builtin_expect(next_page != n64_code_idx, 0)) {                    \
        n64_code_ptr = n64_page_ptr_cache[next_page];                          \
        n64_code_idx = next_page;                                              \
      }                                                                        \
      codop = n64_code_ptr[reg_pc];                                            \
      goto *a_jump_table[codop];                                               \
    } else {                                                                   \
      goto lab_end;                                                            \
    }                                                                          \
  } while (0)

  goto lab_beg;

  {
  lab_end:
    /* HSYNC stuff - count cycles and handle scanline rendering */
    if (cycles > V_HSYNC) {
      CycleNew += cycles;

      /* Call the periodic handler (renders scanline, handles interrupts) */
      I = Loop6502();

      /* Reset the cycle counter */
      cycles = 0;

      /* Handle interrupt if needed */
      if (I) {
        Int6502(I);
      }

      /* Check if we've completed a frame */
      /* scanline wraps from 262 back to 0 when frame completes */
      if (scanline == 0 && !frame_complete) {
        frame_complete = 1;
        return; /* Exit after one frame */
      }
    } else if (CycleNew - cyclecountold >= TimerPeriod) {
      cyclecountold = CycleNew;
      I = TimerInt();
      if (I) {
        Int6502(I);
      }
    }

  lab_beg:
    /* Fetch start instruction for this batch */
    {
      if (__builtin_expect((reg_pc >> 13) != n64_code_idx, 0)) {
        n64_code_idx = reg_pc >> 13;
        n64_code_ptr = n64_page_ptr_cache[n64_code_idx];
      }
      codop = n64_code_ptr[reg_pc];
    }

    /* Jump to instruction handler */
    goto *a_jump_table[codop];

/* Include all the instruction implementations */
/* This is the same as h6280-switch.c but now using the NEXT macro */
#include "core/h6280-switch.c"
  }
}

/*
 * Main emulation loop
 */
static void n64_main_loop(void) {
  uint32_t frame_count = 0;
  uint32_t last_fps_time = 0;
  uint32_t fps_frame_count = 0;

  N64_LOG("Entering main loop, emulator_running=%d", emulator_running);

  /* Initialize emulator state before loop */
  ResetSound();
  osd_gfx_init_normal_mode();

  /* Initialize page pointer cache from PageR for fast instruction fetch */
  for (int i = 0; i < 8; i++) {
    n64_page_ptr_cache[i] = PageR[i];
  }

  /* Force initial linearization of all tiles and sprites */
  memset(vchange, 0xFF, sizeof(hard_pce->vchange));
  memset(vchanges, 0xFF, sizeof(hard_pce->vchanges));

  static uint64_t cpu_ticks_acc = 0;
  static uint64_t gpu_ticks_acc = 0;

  while (emulator_running) {
    frame_count++;
    fps_frame_count++;

    /* Lock display and set up framebuffer BEFORE running emulator */
    disp = display_get();

    /* Handle input */
    n64_handle_input();

    /* RDP-based Rendering Integration */
    /* Check if RDP initialization is ready */
    extern int osd_n64_rdp_is_available(void);
    if (osd_n64_rdp_is_available()) {
      extern void osd_n64_set_display_context(display_context_t disp);
      extern void osd_n64_render_frame_rdp(display_context_t disp);

      osd_n64_set_display_context(disp);
      osd_n64_render_frame_rdp(disp);

      /* Begin RDP frame */
      rdpq_attach(disp, NULL);

      /* Clear screen with RDP using the PCE background color (osd_pal[0]) */
      uint16_t c16 = osd_pal[0];
      color_t fill_color =
          RGBA32(((c16 >> 11) & 0x1F) << 3, ((c16 >> 6) & 0x1F) << 3,
                 ((c16 >> 1) & 0x1F) << 3, 255); /* Always opaque for clear */
      rdpq_set_mode_fill(fill_color);
      rdpq_fill_rectangle(0, 0, N64_SCREEN_WIDTH, N64_SCREEN_HEIGHT);

      uint64_t t0 = get_ticks();
      /* Run emulator for ONE FRAME - it will now enqueue RDP commands */
      n64_run_one_frame();
      uint64_t t1 = get_ticks();
      cpu_ticks_acc += (t1 - t0);

      /* End RDP frame and show display */
      rdpq_detach_wait();
      gpu_ticks_acc += (get_ticks() - t1);
    } else {
      /* Fallback for frame 0 or when RDP is not ready */
      if (frame_count == 1 || frame_count == 0) {
        graphics_fill_screen(disp, 0x0000);
      }
      n64_run_one_frame();
    }

    /* Finalize frame */
    display_show(disp);

    /* FPS counter and measurement */
    if (frame_count % 60 == 0) {
      uint64_t current_time = get_ticks_ms();
      if (last_fps_time > 0) {
        float sec = (current_time - last_fps_time) / 1000.0f;
        float fps = (float)fps_frame_count / sec;
        float avg_cpu = (float)TICKS_TO_MS(cpu_ticks_acc) / 60.0f;
        float avg_gpu = (float)TICKS_TO_MS(gpu_ticks_acc) / 60.0f;

        debugf("Frame %lu - FPS: %.2f (%.1f%%) | CPU: %.2fms GPU: %.2fms\n",
               (unsigned long)frame_count, fps, (fps / 60.0f) * 100.0f, avg_cpu,
               avg_gpu);
      }
      last_fps_time = current_time;
      fps_frame_count = 0;
      cpu_ticks_acc = 0;
      gpu_ticks_acc = 0;
    }
  }
  N64_LOG("Exited main loop");
}

/*
 * Handle controller input
 */
static void n64_handle_input(void) {
  joypad_poll();
  joypad_buttons_t keys_held = joypad_get_buttons_held(JOYPAD_PORT_1);
  joypad_buttons_t keys_pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);

  /* Check for exit (L+R+Start) */
  if (keys_held.l && keys_held.r && keys_held.start) {
    N64_LOG("Exit requested by user");
    emulator_running = false;
    return;
  }

  /* Check for audio toggle (L button) */
  if (keys_pressed.l) {
    extern void osd_n64_sound_toggle(void);
    osd_n64_sound_toggle();
  }

  /* Map N64 controller to PC Engine joypad */
  /* We need to pass the pressed state to our input update function */
  /* joypad_buttons_t has individual bit fields for buttons */
  extern void osd_n64_input_update_new(joypad_buttons_t keys);
  osd_n64_input_update_new(keys_held);
}

/*
 * Update the display
 */
static void n64_update_display(void) {
  /* Perform RDP or Software rendering of the PC Engine buffer to the N64
   * display */
  osd_n64_render_frame(disp);

#if N64_SHOW_FPS
  /* Draw a simple indicator that we're running */
  graphics_draw_box(disp, 10, 10, 20, 20, 0xFFFF); /* White box */
#endif

  /* Show the display */
  display_show(disp);
}
