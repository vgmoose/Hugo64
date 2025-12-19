#ifndef _GLOBAL_H_
#define _GLOBAL_H_

#include "Hugo.h"

/* Resolution: 256x212, 320x256 and 512x256  */

#if 0 // LUDO:
#ifndef HUGO_MAX_WIDTH
#define HUGO_MAX_WIDTH (536 + 32 + 32)
#endif
#ifndef HUGO_MAX_HEIGHT
#define HUGO_MAX_HEIGHT (240 + 64 + 64)
#endif
#else
#ifndef HUGO_MAX_WIDTH
#define HUGO_MAX_WIDTH (320 + 64)
#endif
#ifndef HUGO_MAX_HEIGHT
#define HUGO_MAX_HEIGHT (256 + 64)
#endif
#endif

#define HUGO_WIDTH 256
#define HUGO_HEIGHT 212

#define SNAP_WIDTH 128
#define SNAP_HEIGHT 106

#endif
