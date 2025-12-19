/*
 * N64 OSD Machine Layer Header
 */

#ifndef _OSD_N64_MACHINE_H
#define _OSD_N64_MACHINE_H

#include "../cleantyp.h"

/* Machine initialization and cleanup */
void osd_n64_machine_init(void);
void osd_n64_machine_cleanup(void);

/* Timing functions */
UInt32 osd_n64_get_time_ms(void);
void osd_n64_delay_ms(UInt32 ms);

/* Utility functions */
UInt32 osd_n64_random(void);

#endif /* _OSD_N64_MACHINE_H */
