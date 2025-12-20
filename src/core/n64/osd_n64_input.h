/*
 * N64 OSD Input Layer Header
 */

#ifndef _OSD_N64_INPUT_H
#define _OSD_N64_INPUT_H

#include "../../n64_config.h"
#include <libdragon.h>
#include <stdint.h>

/* Input initialization */
void osd_n64_input_init(void);

/* Input update */
void osd_n64_input_update(struct controller_data *keys);
void osd_n64_input_update_new(joypad_buttons_t keys);

/* Get joypad state */
uint8_t osd_n64_get_joypad(int player);

/* Check button state */
int osd_n64_button_pressed(int player, pce_button_t button);

#endif /* _OSD_N64_INPUT_H */
