/*
 * Linux/Mac OSD Sound Layer
 * Minimal stubs for sound support
 */

#include <stdio.h>

// Sound initialization
void osd_snd_init_sound(void) { printf("Sound: Initialized (stub)\\n"); }

void osd_snd_trash_sound(void) { printf("Sound: Shutdown (stub)\\n"); }

void osd_snd_set_volume(int volume) {
  // No-op
}

// Mix sound (called by core)
void MixSound(unsigned short *dst, int samples) {
  // No-op - no sound output for now
}
