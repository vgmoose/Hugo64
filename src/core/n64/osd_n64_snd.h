/*
 * N64 OSD Sound Layer Header
 */

#ifndef _OSD_N64_SND_H
#define _OSD_N64_SND_H

/* Sound initialization and cleanup */
int osd_n64_sound_init(void);
void osd_n64_sound_shutdown(void);

/* Sound playback */
void osd_n64_sound_play(void *buffer, int length);
void osd_n64_sound_set_volume(int volume);
void osd_n64_sound_toggle(void);

#endif /* _OSD_N64_SND_H */
