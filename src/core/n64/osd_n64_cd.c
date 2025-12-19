/*
 * N64 OSD CD-ROM Layer - Complete Stubs
 *
 * CD-ROM support is disabled for initial N64 port
 * All functions return appropriate stub values
 */

#include "../n64_config.h"
#include <libdragon.h>

/* CD-ROM sector address stub */
unsigned char pce_cd_sectoraddy[4] = {0, 0, 0, 0};

/* CD-ROM function stubs */
int osd_cd_read(void) { return 0; }
int osd_cd_status(void) { return 0; }
int osd_cd_init(void) { return 0; }
int osd_cd_pause(void) { return 0; }
int osd_cd_resume(void) { return 0; }
int osd_cd_length(void) { return 0; }
int osd_cd_nb_tracks(void) { return 0; }
int osd_cd_play_audio_range(int start, int end) { return 0; }
int osd_cd_stop_audio(void) { return 0; }
int osd_cd_track_info(int track, int *start, int *end) { return 0; }
int osd_cd_play_audio_track(int track) { return 0; }
int osd_cd_subchannel_info(void *info) { return 0; }

/* HCD (HuCard/CD) function stubs */
int fill_HCD_info(void) { return 0; }
int read_sector_HCD(void) { return 0; }
int HCD_pause_playing(void) { return 0; }
int HCD_play_track(int track) { return 0; }
int HCD_first_track(void) { return 1; }
int HCD_last_track(void) { return 1; }

/* PC Engine CD handle functions */
int pce_cd_handle_write_1800(unsigned char value) { return 0; }
int pce_cd_handle_read_1800(void) { return 0; }

/* Sound functions */
void osd_snd_init_sound(void) { N64_LOG("OSD: Sound init (stubbed)"); }

void osd_snd_trash_sound(void) { N64_LOG("OSD: Sound trash (stubbed)"); }

void osd_snd_set_volume(int volume) { /* Stub - audio not implemented yet */ }
