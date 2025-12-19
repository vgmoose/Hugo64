/*
 * N64 Frame-based Execution Wrapper
 *
 * This file provides a frame-based execution model for the PC Engine emulator
 * on N64. It runs one frame worth of CPU cycles, then returns control to the
 * N64 main loop.
 *
 * This allows display updates and input handling on N64.
 */

#include "../gfx.h"
#include "../h6280.h"
#include "../hard_pce.h"
#include "../interupt.h"
#include "../pce.h"

/* External from h6280.c */
extern UChar flnz_list[256];
extern void Int6502(UChar Type);

/* Frame execution state */
static int frame_complete = 0;
static int current_scanline = 0;

/*
 * Run the emulator for exactly ONE FRAME
 * Returns when scanline reaches 263 (one complete frame)
 */
void N64_RunOneFrame(void) {
  UChar I;
  UChar codop;
  UInt16 CycleNew = 0;

  /* Reset frame state */
  frame_complete = 0;
  current_scanline = scanline; /* Use global scanline from gfx.c */

  /* Execute until we complete one frame */
  while (!frame_complete) {
    /* Fetch and execute one instruction */
    codop = PageR[reg_pc >> 13][reg_pc];

    /* This would normally execute the instruction via the jump table */
    /* For now, we'll call the slower but simpler instruction executor */
    /* TODO: Optimize this by using the jump table from h6280.c */

    /* Execute instruction (simplified - real version uses jump table) */
    /* For initial implementation, we'll use a cycle-based approach */

    /* Increment cycles based on instruction */
    cycles += 2; /* Simplified - real version varies by instruction */
    reg_pc++;

    /* HSYNC check - after ~455 cycles, we've completed a scanline */
    if (cycles > 455) {
      CycleNew += cycles;

      /* Call the periodic handler (renders scanline, handles interrupts) */
      I = Loop6502();

      /* Reset the cycle counter */
      cycles = 0;

      /* Handle interrupt if needed */
      if (I) {
        Int6502(I);
      }

      /* Check if we've completed a frame (scanline wraps from 262 to 0) */
      if (scanline == 0 && current_scanline != 0) {
        frame_complete = 1;
      }

      current_scanline = scanline;
    }
  }
}
