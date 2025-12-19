/*
 * N64-Compatible Hugo Header
 *
 * This replaces the PSP-specific Hugo.h for N64 builds
 * Contains only the definitions needed by the core emulator
 */

#ifndef _HUGO_H_
#define _HUGO_H_

/* Fix for __packed__ in some PSP SDK headers */
#ifndef __packed__
#define __packed__ __attribute__((__packed__))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Platform detection - check LINUX_MODE first to avoid PSP headers */
#if defined(LINUX_MODE)
/* Linux/PC mode - no PSP headers */
#define PSP_UNCACHE_PTR(p) (p)
#define PSP_NORMAL_PTR(p) (p)

#include <SDL.h>
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;

#elif defined(N64)
/* N64-specific definitions */
/* Note: PSP_UNCACHE_PTR and PSP_NORMAL_PTR are defined in hard_pce.h */

/* Use stdint types instead of PSP types */
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;

#else
/* PSP-specific definitions */
#define PSP_UNCACHE_PTR(p) (((long)(p)) | 0x40000000)
#define PSP_NORMAL_PTR(p) (((long)(p)) & 0xBFFFFFFF)

#include <SDL.h>
#include <pspctrl.h>
#include <psptypes.h>
#endif

/* Common definitions */
#define HUGO_RENDER_NORMAL 0
#define HUGO_RENDER_X125 1
#define HUGO_RENDER_X15 2
#define HUGO_RENDER_X175 3
#define HUGO_RENDER_MAX 4
#define HUGO_LAST_RENDER 4

#define MAX_PATH 256
#define HUGO_MAX_SAVE_STATE 5
#define HUGO_MAX_CHEAT 10

#define HUGO_CHEAT_NONE 0
#define HUGO_CHEAT_ENABLE 1
#define HUGO_CHEAT_DISABLE 2

#define HUGO_CHEAT_COMMENT_SIZE 25

/* Cheat structure */
typedef struct Hugo_cheat_t {
  unsigned char type;
  unsigned short addr;
  unsigned char value;
  char comment[HUGO_CHEAT_COMMENT_SIZE];
} Hugo_cheat_t;

#if defined(N64) || defined(LINUX_MODE)
/* N64/PC-specific save state structure (simplified) */
typedef struct Hugo_save_t {
  void *surface; /* Placeholder for N64/PC */
  char used;
  char thumb;
  uint32_t date; /* Unix timestamp instead of ScePspDateTime */
} Hugo_save_t;

#else
/* PSP-specific save state structure */
typedef struct Hugo_save_t {
  SDL_Surface *surface;
  char used;
  char thumb;
  ScePspDateTime date;
} Hugo_save_t;
#endif

/* Main emulator state structure */
typedef struct Hugo_t {
  Hugo_save_t hugo_save_state[HUGO_MAX_SAVE_STATE];
  Hugo_cheat_t hugo_cheat[HUGO_MAX_CHEAT];

  char hugo_save_name[MAX_PATH];
  char hugo_home_dir[MAX_PATH];

  char comment_present;
  int psp_screenshot_id;
  int psp_cpu_clock;
  int psp_cpu_cdclock;
  char psp_reverse_analog;
  char psp_irdajoy_type;
  char psp_irdajoy_debug;
  char hugo_view_fps;
  int hugo_current_fps;
  int hugo_current_clock;
  char psp_active_joystick;
  char hugo_cdaudio_enable;
  char hugo_snd_enable;
  int hugo_snd_volume;
  int hugo_snd_freq;
  int hugo_overclock;
  int hugo_render_mode;
  char hugo_vsync;
  int hugo_delta_y;
  int hugo_speed_limiter;
  int psp_skip_max_frame;
  int psp_skip_cur_frame;
  int hugo_slow_down_max;
  char hugo_auto_fire;
  char hugo_auto_fire_pressed;
  int hugo_auto_fire_period;
} Hugo_t;

extern Hugo_t HUGO;

/* Function declarations */
extern void main_hugo_send_key_event(int joy_num, int hugo_idx, int key_press);
extern int main_hugo_load_state(char *filename);
extern void main_hugo_force_draw_blit(void);
extern int main_hugo_save_state(char *filename);
extern int main_hugo_load_rom(char *filename);
extern void main_hugo_emulator_reset(void);

#if !defined(N64) && !defined(LINUX_MODE)
/* PSP-specific functions */
extern void myCtrlPeekBufferPositive(SceCtrlData *pc, int count);
extern void myCtrlFastPeekBufferPositive(SceCtrlData *pc, int count);
extern void myPowerSetClockFrequency(int cpu_clock);
extern void hugo_apply_cheats(void);
extern void hugo_treat_command_key(int hugo_idx);
extern void main_hugo_reset_keyboard(void);

extern int hugo_snapshot_load_slot(int slot);
extern int hugo_snapshot_save_slot(int slot);
extern int hugo_snapshot_del_slot(int slot);
extern void hugo_audio_pause(void);
extern void hugo_audio_resume(void);
extern void hugo_emulator_reset(void);

extern void h6280_set_overclock(int factor);
extern void osd_psp_set_sound_freq(int freq);
extern void osd_psp_set_sound_volume(int volume);
extern int hugo_save_settings(void);
extern void hugo_default_settings(void);
extern int hugo_save_cheat(void);
extern int hugo_kbd_save(void);
extern void hugo_joy_load(void);
extern int hugo_joy_save(void);

extern void load_comment_list(void);
extern int load_thumb_if_exists(char *Name);
extern char *load_comment_if_exists(char *Name);
extern int hugo_load_rom(char *FileName, int zip_format);
extern int hugo_load_cd(char *FileName);
extern int hugo_load_file_settings(char *FileName);
extern int hugo_load_file_cheat(char *FileName);
extern void load_thumb_list(void);
extern void MixSound(unsigned short *dst, int samples);

#endif

extern int psp_exit_now;

#ifdef __cplusplus
}
#endif

#endif /* _HUGO_H_ */
