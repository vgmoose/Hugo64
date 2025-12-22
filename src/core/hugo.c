#if !defined(N64) || N64_ENABLE_SAVESTATES
#include <zlib.h>
#endif
#include "hugo.h"

#ifdef HW_RVL
#include "di/di.h"
#endif

/* Forward declarations for functions defined in other files */
extern SInt32 CDLoad(char *name);
extern SInt32 CartLoad(char *name);
extern SInt32 CartLoadBuffer(char *buffer, size_t size);
extern void hard_pce_save(void);
extern void hard_pce_restore(void);
#if !defined(N64)
extern void osd_keyboard_event(int joy_num, int key_id, int key_press);
extern void osd_keyboard_reset(void);
#ifdef PSP
extern void psp_sdl_clear_screen(int color);
extern void psp_sdl_flip(void);
extern int psp_main_menu();
#endif
#endif

struct host_machine host;
struct hugo_options option;

//! Setup the host machine
/*!
 * \param argc The number of argument on command line
 * \param argv The arguments on command line
 * \return zero on success else non zero value
 */
int initialisation(int argc, char *argv[]) {

#ifdef MSDOS
  _crt0_startup_flags |= _CRT0_FLAG_NO_LFN;
  // Disable long filename to avoid mem waste in select_rom func.
#endif

  memset(&option, 0, sizeof(option));

  option.want_stereo = FALSE;
  option.want_fullscreen = FALSE;
  option.want_fullscreen_aspect = FALSE;
  option.configure_joypads = FALSE;
  option.want_hardware_scaling = FALSE;
  option.want_arcade_card_emulation = TRUE;
  option.want_supergraphx_emulation = TRUE;
  option.window_size = 1;

#if defined(ENABLE_NETPLAY)
  option.local_input_mapping[0] = 0;
  option.local_input_mapping[1] = 1;
  option.local_input_mapping[2] = -1;
  option.local_input_mapping[3] = -1;
  option.local_input_mapping[4] = -1;
  strcpy(option.server_hostname, "localhost");
#endif

  /*
   * Most sound cards won't like this value but we'll accept whatever SDL
   * gives us.  This frequency will get us really close to the original
   * pc engine sound behaviour.
   */
  option.want_snd_freq = 21963;

  // Initialise paths
#ifdef PSP
  osd_init_paths(argc, argv);
#else
  osd_init_paths(argc, argv);
#endif

  // Create the log file
  init_log_file();

  // Init the random seed
  srand((unsigned int)time(NULL));

#if !defined(NGC)
  // Read configuration in ini file
  parse_INIfile();

  // Read the command line
  parse_commandline(argc, argv);
#endif

  // Initialise the host machine
  if (!osd_init_machine())
    return -1;

  // If backup memory name hasn't been overriden on command line, use the
  // default
#if 0 // LUDO:
  if ((bmdefault) && (strcmp (bmdefault, "")))
    snprintf (backup_mem, sizeof (backup_mem), "%s%s", short_exe_name,
        bmdefault);
  else
    snprintf (backup_mem, sizeof (backup_mem), "%sbackup.dat",
        short_exe_name);
#endif

  // In case of crash, try to free audio related ressources if possible
  //      atexit (TrashSound);

  // Initialise the input devices
  if (osd_init_input() != 0) {
    fprintf(stderr, "Initialization of input system failed\n");
    return (-2);
  }

  return 0;
}

//! Free ressources of the host machine
/*!
 * Deallocate ressources reserved during the initialisation
 */
void cleanup() {

  osd_shutdown_input();

  // Deinitialise the host machine
  osd_shut_machine();
}

#ifndef NGC
//! Check if a game was asked
/*!
 * \return non zero if a game must be played
 */
int game_asked() { return ((CD_emulation == 1) || (strcmp(cart_name, ""))); }
#endif

//! Run an instance of a rom or cd or iso
/*!
 * \return non zero if another game has to be launched
 */
#ifndef N64
int play_game(void) {
  cart_reload = 0;

  if (CartLoad(cart_name))
    return 0;

  // Initialise the target machine (pce)
  if (InitPCE() != 0)
    return 0;

  osd_gfx_init();

  osd_snd_init_sound();

#if defined(ENABLE_NETPLAY)
  osd_init_netplay();
#endif
  RunPCE();

#if defined(ENABLE_NETPLAY)
  osd_shutdown_netplay();
#endif

  osd_snd_trash_sound();

  osd_gfx_shut_normal_mode();

  TrashPCE();

  return 1;
}
#endif

#if !defined(N64)
int main_hugo(int argc, char **argv) {
  int error = initialisation(argc, argv);
  if (error < 0)
    return error;

#if defined(PSP) && !defined(LINUX_MODE)
  psp_sdl_clear_screen(0);
  psp_sdl_flip();
  psp_sdl_clear_screen(0);
  psp_sdl_flip();
#endif

  // On PSP, if no ROM was loaded via command line, try default.pce
  // if both fail, open the menu
  if (cart_name[0] == '\0' || CartLoad(cart_name)) {
    strcpy(cart_name, "default.pce");
    if (CartLoad(cart_name)) {
#if defined(PSP)
      psp_main_menu();
#endif
    }
  }

  while (1) {
    if (cart_name[0] == '\0' || CartLoad(cart_name)) {
#if defined(PSP)
      // If still no ROM, open menu again or wait
      if (psp_main_menu() <= 0) {
        // User canceled or exit
        break;
      }
#else
      // On non-PSP, just exit if CartLoad failed
      break;
#endif
      continue;
    }
    play_game();
  }
}
#endif

void main_hugo_emulator_reset() { ResetPCE(); }

int main_hugo_load_rom(char *FileName) {
  if (CartLoad(FileName))
    return 0;

  return !InitPCE();
}

#if !defined(N64) || N64_ENABLE_CDROM
int main_hugo_load_cd(char *FileName) {
  if (CartLoad("syscard3.pce"))
    return 0;

  if (CDLoad(FileName))
    return 0;

  return !InitPCE();
}
#endif

#if !defined(N64)
int main_hugo_load_rom_buffer(char *rom_buffer, size_t rom_size) {
  if (CartLoadBuffer(rom_buffer, rom_size))
    return 0;

  return !InitPCE();
}
#endif

int main_hugo_save_state(char *FileName) {
#if !defined(N64) || N64_ENABLE_SAVESTATES
  gzFile a_file; /* gzFile is already a pointer type */

  hard_pce_save();

  if ((a_file = gzopen(FileName, "wb")) != NULL) {
    gzwrite(a_file, hard_pce, sizeof(*hard_pce));
    gzclose(a_file);
    return 0;
  }
  return 1;
#else
  /* Save states not supported on N64 yet */
  return -1;
#endif
}

int main_hugo_load_state(char *FileName) {
#if !defined(N64) || N64_ENABLE_SAVESTATES
  gzFile a_file; /* gzFile is already a pointer type */

  if ((a_file = gzopen(FileName, "rb")) != NULL) {
    gzread(a_file, hard_pce, sizeof(*hard_pce));

    int mmr_index;
    for (mmr_index = 0; mmr_index < 8; mmr_index++) {
      bank_set((UChar)mmr_index, mmr[mmr_index]);
    }

    hard_pce_restore();

    gzclose(a_file);
    return 0;
  }
  return 1;
#else
  /* Save states not supported on N64 yet */
  return -1;
#endif
}

void main_hugo_send_key_event(int joy_num, int key_id, int key_press) {
#if !defined(N64)
  osd_keyboard_event(joy_num, key_id, key_press);
#else
  /* N64: Input handled through controller */
  (void)joy_num;
  (void)key_id;
  (void)key_press;
#endif
}

void main_hugo_reset_keyboard() {
#if !defined(N64)
  osd_keyboard_reset();
#else
  /* N64: No keyboard to reset */
#endif
}
