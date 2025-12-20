/*
 * N64 OSD Sound Layer
 */

#include <libdragon.h>
#include <malloc.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "../../n64_config.h"
#include "../hard_pce.h"
#include "../sound.h"
#include "osd_n64_snd.h"

/* PCE Audio mixing externs */
extern void WriteBuffer_44K(char *buf, int ch, unsigned dwSize);
extern char *sbuf[6];

/* Audio state */
static int audio_initialized = 0;
static volatile int audio_processing_enabled = 1;
static int sample_rate = 44100;
static float user_volume = 1.0f;

/*
 * Toggle audio processing on/off for performance
 */
void osd_n64_sound_toggle(void) {
  audio_processing_enabled = !audio_processing_enabled;
}

/*
 * Audio callback - called by hardware when it needs samples
 * This decouples audio from emulation speed for smoother playback
 */
static void n64_audio_callback(short *buffer, size_t numsamples) {
  static int callback_count = 0;
  callback_count++;

  if (!audio_initialized || !p_io) {
    return;
  }

  /* If audio processing is disabled, we still need to fast-forward the state
   * by calling WriteBuffer_44K(NULL, ...). This avoids guest state stalls.
   * We skip mixing and volume scaling for performance. */
  if (!audio_processing_enabled) {
    for (int i = 0; i < 6; i++) {
      if (sbuf[i]) {
        WriteBuffer_44K(NULL, i, (unsigned)numsamples);
      }
    }
    memset(buffer, 0, numsamples * 2 * sizeof(short));
    return;
  }

  /* Generate samples for each PCE channel */
  for (int i = 0; i < 6; i++) {
    if (sbuf[i]) {
      WriteBuffer_44K(sbuf[i], i, (unsigned)numsamples);
    }
  }

  /* Mix the 6 mono channels into 16-bit stereo */
  int32_t vol_l = (io.psg_volume >> 4) & 0x0F;
  int32_t vol_r = io.psg_volume & 0x0F;

  for (size_t j = 0; j < numsamples; j++) {
    int32_t mixed = 0;
    for (int ch = 0; ch < 6; ch++) {
      if (sbuf[ch]) {
        mixed += (int8_t)sbuf[ch][j];
      }
    }

    /* Scale to 16-bit and apply volume */
    int16_t sample_l = (int16_t)((mixed * 40 * vol_l) / 15);
    int16_t sample_r = (int16_t)((mixed * 40 * vol_r) / 15);

    *buffer++ = sample_l;
    *buffer++ = sample_r;
  }
}

/*
 * Initialize sound system
 */
int osd_n64_sound_init(void) {
  if (audio_initialized)
    return 1;

  debugf("OSD: Initializing N64 sound layer (44.1kHz)...\n");

  /* Initialize libdragon audio with 4 buffers */
  audio_init(sample_rate, 4);

  /* Initialize PCE core sound buffers (sbuf) FIRST */
  extern int InitSound(void);
  InitSound();

  /* Initialize master volume to max so we hear something immediately */
  io.psg_volume = 0xFF;

  /* Register our callback for hardware-driven audio */
  audio_set_buffer_callback(n64_audio_callback);

  /* Set initialized flag BEFORE starting the pump */
  audio_initialized = 1;
  audio_processing_enabled = 1;

  /* Start audio playback */
  audio_pause(false);

  /* Call audio_write_silence to trigger the first DMA. */
  audio_write_silence();

  debugf("OSD: Sound system initialized and pump started.\n");

  return 1;
}

/*
 * Shutdown sound system
 */
void osd_n64_sound_shutdown(void) {
  if (!audio_initialized)
    return;

  N64_LOG("Shutting down N64 sound layer");
  audio_close();
  audio_initialized = 0;
}

/*
 * Reset sound system
 */
void ResetSound(void) {
  N64_LOG("Resetting sound system");
  /* PCE core handles channel state reset */
}

/*
 * Mix and output audio for the current frame
 * Returns the actual number of samples mixed
 */
int osd_n64_mix_audio(void) {
  if (!audio_initialized)
    return 0;

  /* Fractional sample accumulation for precise timing */
  static float sample_accumulator = 0.0f;
  const float samples_per_frame = 44100.0f / 60.0f; /* 735.0 exactly */

  /* Calculate samples for this frame with fractional tracking */
  sample_accumulator += samples_per_frame;
  int samples_to_mix = (int)sample_accumulator;
  sample_accumulator -= (float)samples_to_mix;

  /* Safety bounds */
  if (samples_to_mix > 2048)
    samples_to_mix = 2048;
  if (samples_to_mix < 1)
    return 0;

  static int16_t mix_buffer[2048 * 2]; /* Enough for stereo 44.1kHz frame */

  /* 1. Tell PCE core to generate 8-bit mono samples for each channel */
  for (int i = 0; i < 6; i++) {
    if (sbuf[i]) {
      WriteBuffer_44K(sbuf[i], i, samples_to_mix);
    }
  }

  /* 2. Mix the 6 mono channels into 16-bit stereo */
  /* PCE master volume is (io.psg_volume & 0x0F) and (io.psg_volume >> 4) */
  /* Using integer math for performance (0-15 scale) */
  int32_t vol_l = (io.psg_volume >> 4) & 0x0F;
  int32_t vol_r = io.psg_volume & 0x0F;

  int16_t *dst = mix_buffer;
  for (int j = 0; j < samples_to_mix; j++) {
    int32_t mixed = 0;
    for (int ch = 0; ch < 6; ch++) {
      if (sbuf[ch]) {
        mixed += (int8_t)sbuf[ch][j];
      }
    }

    /* Scale to 16-bit and apply volume */
    /* PCE generates roughly -128..127 per channel. 6 channels = -768..762 */
    /* Target 16-bit range (-32768..32767). mixed * 40 is ~ -30720..30480. */
    /* We apply the 0-15 master volume then divide to normalize. */
    int16_t sample_l = (int16_t)((mixed * 40 * vol_l) / 15);
    int16_t sample_r = (int16_t)((mixed * 40 * vol_r) / 15);

    *dst++ = sample_l;
    *dst++ = sample_r;
  }

  /* 3. Push to N64 audio hardware (non-blocking to avoid freezes) */
  audio_push(mix_buffer, samples_to_mix, false);

  return samples_to_mix;
}

/*
 * Legacy stubs used by some core parts
 */
void hugo_render_update(void) {
  /* This is now handled in n64_main.c by osd_n64_render_frame */
}

void psp_update_keys(void) {
  /* This is now handled in n64_main.c by joypad_poll */
}

void osd_n64_sound_play(void *buffer, int length) {
  /* Not used in the current mixing model */
}

void osd_n64_sound_set_volume(int volume) { user_volume = volume / 100.0f; }
