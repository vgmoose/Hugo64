/*
 * N64 Debug Helpers
 *
 * Debugging utilities for diagnosing retail ROM issues and performance problems
 * Include this file in n64_main.c or create a separate n64_debug.c
 */

#ifndef N64_DEBUG_HELPERS_H
#define N64_DEBUG_HELPERS_H

#include "core/hard_pce.h"
#include "core/pce.h"
#include "n64_config.h"

/* ============================================================================
 * Configuration - Enable/Disable Logging Categories
 * ============================================================================
 */

#define DEBUG_ROM_HEADER 1      // Log ROM header info on load
#define DEBUG_EXECUTION_TRACE 1 // Log CPU execution (first N instructions)
#define DEBUG_IO_OPERATIONS 1   // Log VDC/VCE/Timer I/O
#define DEBUG_INTERRUPTS 1      // Log interrupt handling
#define DEBUG_VBLANK 1          // Log VBlank events
#define DEBUG_INFINITE_LOOPS 1  // Detect and log infinite loops
#define DEBUG_MEMORY_WATCH 0    // Watch specific memory addresses (very noisy)

/* Trace limits */
#define MAX_EXECUTION_TRACE 2000 // Trace first 2000 instructions
#define MAX_IO_LOGS 500          // Log first 500 I/O operations
#define MAX_INT_LOGS 100         // Log first 100 interrupts
#define MAX_VBLANK_LOGS 30       // Log first 30 VBlanks

/* ============================================================================
 * ROM Header Analysis
 * ============================================================================
 */

static void debug_rom_header(UChar *rom, int size) {
#if DEBUG_ROM_HEADER
  N64_LOG("=== ROM HEADER ANALYSIS ===");
  N64_LOG("ROM Size: %d bytes (0x%X)", size, size);

  // Identify ROM size
  if (size == 262144)
    N64_LOG("  -> 256KB ROM (2Mbit) - Common HuCard size");
  else if (size == 524288)
    N64_LOG("  -> 512KB ROM (4Mbit)");
  else if (size == 1048576)
    N64_LOG("  -> 1MB ROM (8Mbit)");
  else
    N64_LOG("  -> WARNING: Non-standard ROM size!");

  // Check interrupt vectors (at end of ROM)
  UInt16 reset_vec = rom[size - 2] | (rom[size - 1] << 8);
  UInt16 irq1_vec = rom[size - 8] | (rom[size - 7] << 8);
  UInt16 irq2_vec = rom[size - 6] | (rom[size - 5] << 8);
  UInt16 timer_vec = rom[size - 4] | (rom[size - 3] << 8);

  N64_LOG("Interrupt Vectors:");
  N64_LOG("  Reset:  0x%04X (at ROM offset 0x%X)", reset_vec, size - 2);
  N64_LOG("  IRQ1:   0x%04X (at ROM offset 0x%X)", irq1_vec, size - 8);
  N64_LOG("  IRQ2:   0x%04X (at ROM offset 0x%X)", irq2_vec, size - 6);
  N64_LOG("  Timer:  0x%04X (at ROM offset 0x%X)", timer_vec, size - 4);

  // Sanity check vectors
  if (reset_vec < 0x8000 || reset_vec >= 0xFFF0) {
    N64_LOG("  WARNING: Reset vector looks suspicious!");
  }

  // Check for common ROM patterns
  if (rom[0] == 0x40 && rom[1] == 0x00) {
    N64_LOG("  -> ROM starts with RTI (0x40) - Possible interrupt stub");
  }

  // Dump first 64 bytes
  N64_LOG("First 64 bytes of ROM:");
  for (int i = 0; i < 64; i += 16) {
    N64_LOG("  %04X: %02X %02X %02X %02X %02X %02X %02X %02X  "
            "%02X %02X %02X %02X %02X %02X %02X %02X",
            i, rom[i + 0], rom[i + 1], rom[i + 2], rom[i + 3], rom[i + 4],
            rom[i + 5], rom[i + 6], rom[i + 7], rom[i + 8], rom[i + 9],
            rom[i + 10], rom[i + 11], rom[i + 12], rom[i + 13], rom[i + 14],
            rom[i + 15]);
  }

  // Dump last 64 bytes (where vectors are)
  N64_LOG("Last 64 bytes of ROM (vectors):");
  for (int i = size - 64; i < size; i += 16) {
    N64_LOG("  %04X: %02X %02X %02X %02X %02X %02X %02X %02X  "
            "%02X %02X %02X %02X %02X %02X %02X %02X",
            i, rom[i + 0], rom[i + 1], rom[i + 2], rom[i + 3], rom[i + 4],
            rom[i + 5], rom[i + 6], rom[i + 7], rom[i + 8], rom[i + 9],
            rom[i + 10], rom[i + 11], rom[i + 12], rom[i + 13], rom[i + 14],
            rom[i + 15]);
  }

  N64_LOG("=== END ROM HEADER ===\n");
#endif
}

/* ============================================================================
 * CPU Execution Trace
 * ============================================================================
 */

static void debug_trace_instruction(void) {
#if DEBUG_EXECUTION_TRACE
  static int trace_count = 0;

  if (trace_count >= MAX_EXECUTION_TRACE)
    return;

  // Log every instruction for first 500, then every 10th
  if (trace_count < 500 || trace_count % 10 == 0) {
    extern UInt16 reg_pc;
    extern UChar reg_a, reg_x, reg_y, reg_p, reg_s;
    extern UInt32 cycles;
    extern UInt32 scanline;

    N64_LOG("[TRACE %04d] PC=%04X A=%02X X=%02X Y=%02X P=%02X SP=%02X "
            "CYC=%d SCN=%d",
            trace_count, reg_pc, reg_a, reg_x, reg_y, reg_p, reg_s, cycles,
            scanline);
  }

  trace_count++;

  if (trace_count == MAX_EXECUTION_TRACE) {
    N64_LOG("=== EXECUTION TRACE COMPLETE (%d instructions) ===\n",
            MAX_EXECUTION_TRACE);
  }
#endif
}

/* ============================================================================
 * Infinite Loop Detection
 * ============================================================================
 */

static void debug_detect_infinite_loop(void) {
#if DEBUG_INFINITE_LOOPS
  static UInt16 last_pc[20];
  static int pc_index = 0;
  static int loop_detected = 0;

  if (loop_detected)
    return;

  extern UInt16 reg_pc;
  extern UChar reg_a, reg_x, reg_y, reg_p;
  extern UChar *zp_base;

  last_pc[pc_index++ % 20] = reg_pc;

  // Check if we've been at the same PC for 20 consecutive instructions
  if (pc_index >= 20) {
    int all_same = 1;
    for (int i = 1; i < 20; i++) {
      if (last_pc[i] != last_pc[0]) {
        all_same = 0;
        break;
      }
    }

    if (all_same) {
      N64_LOG("\n!!! INFINITE LOOP DETECTED !!!");
      N64_LOG("Stuck at PC=0x%04X", reg_pc);
      N64_LOG("Registers: A=%02X X=%02X Y=%02X P=%02X", reg_a, reg_x, reg_y,
              reg_p);

      // Dump zero page
      N64_LOG("Zero Page Dump:");
      for (int i = 0; i < 64; i += 16) {
        N64_LOG("  $%02X: %02X %02X %02X %02X %02X %02X %02X %02X  "
                "%02X %02X %02X %02X %02X %02X %02X %02X",
                i, zp_base[i + 0], zp_base[i + 1], zp_base[i + 2],
                zp_base[i + 3], zp_base[i + 4], zp_base[i + 5], zp_base[i + 6],
                zp_base[i + 7], zp_base[i + 8], zp_base[i + 9], zp_base[i + 10],
                zp_base[i + 11], zp_base[i + 12], zp_base[i + 13],
                zp_base[i + 14], zp_base[i + 15]);
      }

      // Dump instruction bytes at PC
      extern UChar *PageR[];
      UChar *code = PageR[reg_pc >> 13] + reg_pc;
      N64_LOG("Code at PC:");
      N64_LOG("  %04X: %02X %02X %02X %02X %02X %02X %02X %02X", reg_pc,
              code[0], code[1], code[2], code[3], code[4], code[5], code[6],
              code[7]);

      loop_detected = 1;
    }
  }
#endif
}

/* ============================================================================
 * I/O Operation Logging
 * ============================================================================
 */

static const char *vdc_reg_names[] = {"MAWR", "MARR", "VWR",  "RES3", "RES4",
                                      "CR",   "RCR",  "BXR",  "BYR",  "MWR",
                                      "HSR",  "HDR",  "VPR",  "VDW",  "VCR",
                                      "DCR",  "SOUR", "DESR", "LENR", "SATB"};

static void debug_io_write(UInt16 addr, UChar data) {
#if DEBUG_IO_OPERATIONS
  static int io_log_count = 0;

  if (io_log_count >= MAX_IO_LOGS)
    return;

  extern UInt16 reg_pc;

  // VDC operations (0x0000-0x0003)
  if (addr >= 0x0000 && addr <= 0x0003) {
    if (addr == 0x0000) {
      int reg_num = data & 0x1F;
      const char *reg_name =
          (reg_num < 20) ? vdc_reg_names[reg_num] : "INVALID";
      N64_LOG("[IO %03d] VDC Reg Select: %d (%s) at PC=%04X", io_log_count,
              reg_num, reg_name, reg_pc);
    } else if (addr == 0x0002) {
      extern IO *p_io;
      int reg_num = p_io->vdc_reg;
      const char *reg_name =
          (reg_num < 20) ? vdc_reg_names[reg_num] : "INVALID";
      N64_LOG("[IO %03d] VDC Write to %s (reg %d): LSB=0x%02X at PC=%04X",
              io_log_count, reg_name, reg_num, data, reg_pc);
    } else if (addr == 0x0003) {
      extern IO *p_io;
      int reg_num = p_io->vdc_reg;
      const char *reg_name =
          (reg_num < 20) ? vdc_reg_names[reg_num] : "INVALID";
      N64_LOG("[IO %03d] VDC Write to %s (reg %d): MSB=0x%02X at PC=%04X",
              io_log_count, reg_name, reg_num, data, reg_pc);
    }
    io_log_count++;
  }

  // VCE operations (0x0400-0x0405)
  else if (addr >= 0x0400 && addr <= 0x0405) {
    const char *vce_names[] = {"Control",         "RES1",
                               "Color Index LSB", "Color Index MSB",
                               "Color Data LSB",  "Color Data MSB"};
    N64_LOG("[IO %03d] VCE %s (0x%04X) = 0x%02X at PC=%04X", io_log_count,
            vce_names[addr - 0x0400], addr, data, reg_pc);
    io_log_count++;
  }

  // Timer operations (0x0C00-0x0C01)
  else if (addr == 0x0C00 || addr == 0x0C01) {
    const char *timer_name = (addr == 0x0C00) ? "Counter" : "Control";
    N64_LOG("[IO %03d] Timer %s = 0x%02X at PC=%04X", io_log_count, timer_name,
            data, reg_pc);
    io_log_count++;
  }

  if (io_log_count == MAX_IO_LOGS) {
    N64_LOG("=== I/O LOGGING COMPLETE (%d operations) ===\n", MAX_IO_LOGS);
  }
#endif
}

static void debug_io_read(UInt16 addr, UChar data) {
#if DEBUG_IO_OPERATIONS
  static int io_read_count = 0;

  if (io_read_count >= MAX_IO_LOGS / 2)
    return; // Log fewer reads

  extern UInt16 reg_pc;

  // VDC status reads are common, only log first few
  if (addr == 0x0000 && io_read_count < 50) {
    extern IO *p_io;
    N64_LOG("[IO READ %03d] VDC Status = 0x%02X at PC=%04X", io_read_count,
            data, reg_pc);
    io_read_count++;
  }
#endif
}

/* ============================================================================
 * Interrupt Logging
 * ============================================================================
 */

static void debug_interrupt(UChar int_type) {
#if DEBUG_INTERRUPTS
  static int int_count = 0;

  if (int_count >= MAX_INT_LOGS)
    return;

  extern UInt16 reg_pc;
  extern UInt32 cycles, scanline;
  extern IO *p_io;

  const char *int_names[] = {"NONE", "IRQ", "NMI", "TIMER", "IRQ2"};
  const char *int_name = (int_type <= 4) ? int_names[int_type] : "UNKNOWN";

  N64_LOG("[INT %03d] Type=%s PC=%04X Scanline=%d Cycles=%d", int_count,
          int_name, reg_pc, scanline, cycles);

  // Log which vector is being used
  UInt16 vector_addr = 0;
  switch (int_type) {
  case 1:
    vector_addr = 0xFFF8;
    break; // IRQ
  case 2:
    vector_addr = 0xFFFA;
    break; // NMI
  case 3:
    vector_addr = 0xFFFC;
    break; // TIMER
  case 4:
    vector_addr = 0xFFFE;
    break; // IRQ2
  }

  if (vector_addr) {
    extern UChar *PageR[];
    UChar *vec_ptr = PageR[vector_addr >> 13] + vector_addr;
    UInt16 handler = vec_ptr[0] | (vec_ptr[1] << 8);
    N64_LOG("    Vector 0x%04X -> Handler 0x%04X", vector_addr, handler);
  }

  // Log VDC status
  N64_LOG("    VDC Status: 0x%02X (VBlank=%d RasHit=%d SATB=%d)", p_io->vdc_status,
          (p_io->vdc_status & 0x20) ? 1 : 0,  // VBlank
          (p_io->vdc_status & 0x04) ? 1 : 0,  // RasHit
          (p_io->vdc_status & 0x08) ? 1 : 0); // SATB

  int_count++;

  if (int_count == MAX_INT_LOGS) {
    N64_LOG("=== INTERRUPT LOGGING COMPLETE (%d interrupts) ===\n",
            MAX_INT_LOGS);
  }
#endif
}

/* ============================================================================
 * VBlank Logging
 * ============================================================================
 */

static void debug_vblank(void) {
#if DEBUG_VBLANK
  static int vblank_count = 0;
  static UInt32 last_vblank_cycles = 0;

  if (vblank_count >= MAX_VBLANK_LOGS)
    return;

  extern UInt32 cycles, scanline;
  extern IO *p_io;

  UInt32 cycle_delta = cycles - last_vblank_cycles;

  N64_LOG("[VBLANK %03d] Scanline=%d Cycles=%d Delta=%d", vblank_count,
          scanline, cycles, cycle_delta);

  // Log VDC control register state
  N64_LOG("    CR=0x%04X (VBlankON=%d RasHitON=%d SpriteON=%d ScreenON=%d)",
          p_io->VDC[5].W,                   // CR register
          (p_io->VDC[5].W & 0x08) ? 1 : 0,  // VBlank interrupt enable
          (p_io->VDC[5].W & 0x04) ? 1 : 0,  // Raster hit enable
          (p_io->VDC[5].W & 0x40) ? 1 : 0,  // Sprite enable
          (p_io->VDC[5].W & 0x80) ? 1 : 0); // Screen enable

  N64_LOG("    Status=0x%02X", p_io->vdc_status);

  last_vblank_cycles = cycles;
  vblank_count++;

  if (vblank_count == MAX_VBLANK_LOGS) {
    N64_LOG("=== VBLANK LOGGING COMPLETE (%d vblanks) ===\n", MAX_VBLANK_LOGS);
  }
#endif
}

/* ============================================================================
 * Memory Watchpoints (Very Noisy - Disabled by Default)
 * ============================================================================
 */

static void debug_memory_watch(UInt16 addr, UChar value, int is_write) {
#if DEBUG_MEMORY_WATCH
  // Watch specific zero-page addresses
  static const UInt16 watch_addrs[] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15};
  static int watch_counts[6] = {0};
  static const int MAX_WATCH_PER_ADDR = 10;

  extern UInt16 reg_pc;

  for (int i = 0; i < 6; i++) {
    if (addr == watch_addrs[i] && watch_counts[i] < MAX_WATCH_PER_ADDR) {
      N64_LOG("[WATCH] %s ZP[0x%02X] = 0x%02X at PC=0x%04X",
              is_write ? "WRITE" : "READ", addr, value, reg_pc);
      watch_counts[i]++;
    }
  }
#endif
}

/* ============================================================================
 * Call These Functions from Your Code
 * ============================================================================
 */

/*
 * Add to CartLoad() or wherever ROM is loaded:
 *     debug_rom_header(ROM, ROM_size);
 *
 * Add to n64_run_one_frame() at the start of the instruction loop:
 *     debug_trace_instruction();
 *     debug_detect_infinite_loop();
 *
 * Add to IO_write() in hard_pce.c:
 *     debug_io_write(A, V);
 *
 * Add to IO_read() in hard_pce.c:
 *     debug_io_read(A, result);
 *
 * Add to Int6502():
 *     debug_interrupt(Type);
 *
 * Add to Loop6502() when entering VBlank (scanline == 14 + 242):
 *     debug_vblank();
 *
 * Add to get_8bit_zp() and put_8bit_zp() for memory watches:
 *     debug_memory_watch(zp_addr, byte, is_write);
 */

#endif /* N64_DEBUG_HELPERS_H */
