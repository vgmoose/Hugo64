/*
 * N64 OSD Input Layer
 *
 * Controller input handling for N64 port
 */

#include <libdragon.h>
#include <stdio.h>
#include <string.h>

#include "../n64_config.h"
#include "hard_pce.h"
#include "osd_n64_input.h"

/* PC Engine joypad state */
static uint8_t pce_joypad[5] = {0, 0, 0, 0, 0}; /* Support up to 5 players */

/* PC Engine button bit positions (for bit shifting) */
/* PC Engine button bit positions (for bit shifting) */
/* NOTE: hard_pce.c expects:
 * SEL=0: Buttons (I, II, SEL, RUN) -> Bits 0-3
 * SEL=1: D-Pad (UP, RIGHT, DOWN, LEFT) -> Bits 4-7 (shifted to 0-3)
 */
#define PCE_BTN_I 0      /* Button I */
#define PCE_BTN_II 1     /* Button II */
#define PCE_BTN_SELECT 2 /* Select */
#define PCE_BTN_RUN 3    /* Run */
#define PCE_BTN_UP 4
#define PCE_BTN_RIGHT 5
#define PCE_BTN_DOWN 6
#define PCE_BTN_LEFT 7

/* Button mapping */
static const struct {
  uint32_t n64_button;
  uint8_t pce_button;
} button_map[] = {
    /* D-Pad */
    {0, PCE_BTN_UP},    /* Will use keys.c[0].up */
    {0, PCE_BTN_DOWN},  /* Will use keys.c[0].down */
    {0, PCE_BTN_LEFT},  /* Will use keys.c[0].left */
    {0, PCE_BTN_RIGHT}, /* Will use keys.c[0].right */

    /* Buttons */
    {0, PCE_BTN_I},      /* B button */
    {0, PCE_BTN_II},     /* A button */
    {0, PCE_BTN_SELECT}, /* Z button */
    {0, PCE_BTN_RUN},    /* START button */
};

/*
 * Initialize input system
 */
void osd_n64_input_init(void) {
  N64_LOG("Initializing N64 input layer...");

  /* Clear joypad state */
  memset(pce_joypad, 0, sizeof(pce_joypad));

  /* Initialize io.JOY[] to all buttons released (active-low, so 0xFF) */
  for (int i = 0; i < 5; i++) {
    io.JOY[i] = 0xFF; /* All buttons released */
  }

  N64_LOG("N64 input layer initialized");
}

/*
 * Update input state from N64 controller
 */
void osd_n64_input_update(struct controller_data *keys) {
  if (!keys) {
    return;
  }

  /* Access the global io structure */
  /* io is a macro that expands to (*p_io), so we don't need to declare it */

  /* PC Engine joypad internal storage is Active-High (1 = pressed, 0 =
   * released) */
  /* because hard_pce.c XORs it with 0xFF when reading. */

  /* Start with all buttons released (0) */
  uint8_t joypad = 0x00;

  /* Map D-Pad (Active-High) */
  if (keys->c[0].up)
    joypad |= (1 << PCE_BTN_UP);
  if (keys->c[0].down)
    joypad |= (1 << PCE_BTN_DOWN);
  if (keys->c[0].left)
    joypad |= (1 << PCE_BTN_LEFT);
  if (keys->c[0].right)
    joypad |= (1 << PCE_BTN_RIGHT);

  /* Map buttons (Active-High) */
  if (keys->c[0].B)
    joypad |= (1 << PCE_BTN_I); /* B -> I */
  if (keys->c[0].A)
    joypad |= (1 << PCE_BTN_II); /* A -> II */
  if (keys->c[0].Z)
    joypad |= (1 << PCE_BTN_SELECT); /* Z -> SELECT */
  if (keys->c[0].start)
    joypad |= (1 << PCE_BTN_RUN); /* START -> RUN */

  /* Update emulator joypad state for player 1 */
  io.JOY[0] = joypad;

  /* Also update internal state for compatibility */
  pce_joypad[0] = joypad;

  /* Log input occasionally for debugging */
  static int input_log_count = 0;
  if (joypad != 0x00 && input_log_count < 20) {
    N64_LOG("[INPUT] Joypad[0]=0x%02x (Up=%d Down=%d Left=%d Right=%d A=%d "
            "B=%d Start=%d Z=%d)",
            joypad, keys->c[0].up, keys->c[0].down, keys->c[0].left,
            keys->c[0].right, keys->c[0].A, keys->c[0].B, keys->c[0].start,
            keys->c[0].Z);
    input_log_count++;
  }
}

/*
 * Get PC Engine joypad state
 * Called by the emulator core
 */
uint8_t osd_n64_get_joypad(int player) {
  if (player < 0 || player >= 5) {
    return 0;
  }
  return pce_joypad[player];
}

/*
 * Check if a specific button is pressed
 */
int osd_n64_button_pressed(int player, pce_button_t button) {
  if (player < 0 || player >= 5) {
    return 0;
  }
  return (pce_joypad[player] & (1 << button)) != 0;
}

/*
 * OSD input functions called by hugo.c
 */
int osd_init_input(void) {
  N64_LOG("OSD: Initializing input...");
  osd_n64_input_init();
  return 0; /* Success */
}

void osd_shutdown_input(void) {
  N64_LOG("OSD: Shutting down input...");
  /* Nothing to cleanup for N64 input */
}
