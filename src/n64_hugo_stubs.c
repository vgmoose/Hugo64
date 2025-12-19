/*
 * N64 Hugo Stubs
 *
 * Stub implementations of Hugo-specific functions for N64
 */

#include "Hugo.h"
#include "n64_config.h"
#include <libdragon.h>
#include <stdio.h>
#include <string.h>

/* Global Hugo state */
Hugo_t HUGO;

/* Stub implementations of functions declared in Hugo.h */

void main_hugo_send_key_event(int joy_num, int hugo_idx, int key_press) {
  /* TODO: Implement key event handling */
  N64_VERBOSE("Key event: joy=%d idx=%d press=%d", joy_num, hugo_idx,
              key_press);
}

int main_hugo_load_state(char *filename) {
  /* TODO: Implement save state loading */
  N64_LOG("Load state: %s (not implemented)", filename);
  return -1;
}

void main_hugo_force_draw_blit(void) {
  /* TODO: Implement forced blit */
  N64_VERBOSE("Force draw blit");
}

int main_hugo_save_state(char *filename) {
  /* TODO: Implement save state saving */
  N64_LOG("Save state: %s (not implemented)", filename);
  return -1;
}

int main_hugo_load_rom(char *filename) {
  /* TODO: Implement ROM loading */
  N64_LOG("Load ROM: %s", filename);
  /* For now, use the core's CartLoad function */
  extern int CartLoad(char *name);
  return CartLoad(filename);
}

void main_hugo_emulator_reset(void) {
  /* TODO: Implement emulator reset */
  N64_LOG("Emulator reset");
  extern int ResetPCE(void);
  ResetPCE();
}

/* Initialize Hugo state */
void n64_hugo_init(void) {
  memset(&HUGO, 0, sizeof(Hugo_t));

  /* Set default values */
  strcpy(HUGO.hugo_home_dir, "rom:/");
  strcpy(HUGO.hugo_save_name, "default");

  HUGO.hugo_snd_enable = 1;
  HUGO.hugo_snd_volume = 100;
  HUGO.hugo_view_fps = 1;
  HUGO.hugo_render_mode = HUGO_RENDER_NORMAL;
  HUGO.hugo_speed_limiter = 60;
  HUGO.psp_skip_max_frame = 0;
  HUGO.psp_skip_cur_frame = 0;

  N64_LOG("Hugo state initialized");
}
