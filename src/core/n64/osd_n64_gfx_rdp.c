#include <libdragon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../n64_config.h"
#include "../gfx.h"
#include "../hard_pce.h"
#include "../pce.h"
#include "osd_n64_gfx.h"

/* RDP headers */
#include <display.h>
#include <graphics.h>
#include <rdpq.h>
#include <rdpq_attach.h>
#include <rdpq_mode.h>
#include <rdpq_rect.h>
#include <rdpq_tex.h>
#include <surface.h>

/* External references */
extern UInt16 *osd_gfx_buffer; /* PC Engine framebuffer (16-bit) */
extern UInt16 osd_pal[512];    /* N64 palette (RGB5551) */

/* RDP surfaces */
static surface_t rdp_surf;
static surface_t rdp_tiles_surf;
static surface_t rdp_sprites_surf;
static int rdp_initialized = 0;

/* PCE VRAM references for direct RDP access */
extern UChar *VRAM;  /* Raw VRAM */
extern UChar *VRAM2; /* Linearized CI4 Tiles (8x8) */
extern UChar *VRAMS; /* Linearized CI4 Sprites (16x16, etc) */

/* Current palette state in TMEM */
static int palettes_in_tmem = -1; /* -1 = none, 0 = tiles, 1 = sprites */

/*
 * Initialize RDP rendering system
 */
int osd_n64_rdp_init(void) {
  if (rdp_initialized)
    return 1;

  N64_LOG("Initializing RDPQ rendering system...");

  /* Initialize RDPQ library */
  rdpq_init();

  /* 1. Create surface pointing to the core's 16-bit intermediate buffer (for
   * fallback) */
  rdp_surf = surface_make(osd_gfx_buffer, FMT_RGBA16, 512, 240, 2 * XBUF_WIDTH);

  /* 2. Create surface for the linearized PCE Tiles (VRAM2) */
  /* PCE has 2048 tiles of 8x8 pixels at 4bpp (CI4).
   * We treat it as one tall surface: 8 pixels wide, 2048*8 pixels tall.
   * Stride is 4 bytes (8 pixels * 0.5 bytes per pixel).
   */
  rdp_tiles_surf = surface_make(VRAM2, FMT_CI4, 8, 2048 * 8, 4);

  /* 3. Create surface for the linearized PCE Sprites (VRAMS) */
  /* PCE has 512 sprites of 16x16 pixels at 4bpp (CI4).
   * We treat it as one tall surface: 16 pixels wide, 512*16 pixels tall.
   * Stride is 8 bytes (16 pixels * 0.5 bytes per pixel).
   */
  rdp_sprites_surf = surface_make(VRAMS, FMT_CI4, 16, 512 * 16, 8);

  rdp_initialized = 1;
  return 1;
}

/*
 * Shutdown RDP rendering
 */
void osd_n64_rdp_shutdown(void) { rdp_initialized = 0; }

void RefreshLine_RDPQ(int Y1, int Y2) {
  if (!rdp_initialized)
    return;

  /* Force palette upload if needed */
  if (palettes_in_tmem != 0) {
    data_cache_hit_writeback(osd_pal, 256 * 2);
    rdpq_tex_upload_tlut(osd_pal, 0, 256);
    palettes_in_tmem = 0;
  }

  /* Configure RDP for CI4 tiles */
  rdpq_set_mode_standard();
  rdpq_mode_filter(FILTER_POINT);
  rdpq_mode_alphacompare(1);
  rdpq_mode_tlut(TLUT_RGBA16);
  rdpq_mode_combiner(RDPQ_COMBINER_TEX);

  int XW = io.screen_w / 8 + 1;
  int scroll_x_fine = ScrollX & 7;

  /* N64: Correctly offset into tiles based on the starting line Y1 */
  int base_y = Y1 + ScrollY - ScrollYDiff;
  int scroll_y_fine = base_y & 7;
  int ty = base_y >> 3;

  int off_x = (N64_SCREEN_WIDTH - io.screen_w) / 2;
  int off_y = (N64_SCREEN_HEIGHT - 224) / 2;

  Y2++; /* Exclusive to inclusive range for the loop */

  int last_no = -1;
  int last_pal = -1;

  for (int Line = Y1; Line < Y2;) {
    int line_y = ty & (io.bg_h - 1);
    UInt16 *p_vram_line = ((UInt16 *)VRAM) + (line_y * io.bg_w);
    int tx_start = ScrollX / 8;
    int h = 8 - scroll_y_fine;
    if (h > Y2 - Line)
      h = Y2 - Line;

    for (int X1 = 0; X1 < XW; X1++) {
      int tx = tx_start + X1;
      int x_idx = tx & (io.bg_w - 1);
      int no_raw = p_vram_line[x_idx];
#ifdef BIG_ENDIAN_SYSTEM
      no_raw = ((no_raw & 0xFF) << 8) | ((no_raw >> 8) & 0xFF);
#endif
      int pal_idx = (no_raw >> 12) & 0xF;
      int no = no_raw & 0x7FF;

      /* Linearize tile if modified */
      int tile_idx = no >> 3;
      int mask = 1 << (no & 0x7);
      if (vchange[tile_idx] & mask) {
        extern void plane2pixel(int no);
        plane2pixel(no);
        vchange[tile_idx] &= ~mask;
        data_cache_hit_writeback(VRAM2 + (no * 32), 32);
        /* Force re-upload if tile data changed */
        last_no = -1;
      }

      /* Upload tile if different from previous */
      if (no != last_no || pal_idx != last_pal) {
        surface_t tile_surf = surface_make(VRAM2 + (no * 32), FMT_CI4, 8, 8, 4);
        rdpq_tex_upload(TILE0, &tile_surf,
                        &(rdpq_texparms_t){.palette = pal_idx});
        last_no = no;
        last_pal = pal_idx;
      }

      int dest_x = off_x + (X1 * 8) - scroll_x_fine;
      int dest_y = off_y + Line;
      rdpq_texture_rectangle(TILE0, dest_x, dest_y, dest_x + 8, dest_y + h, 0,
                             scroll_y_fine);
    }

    Line += h;
    ty++;
    scroll_y_fine = 0;
  }
}

/*
 * Refresh sprites using RDPQ
 */
void RefreshSprite_RDPQ(int Y1, int Y2, int bg) {
  if (!rdp_initialized || !rdpq_is_attached())
    return;

  /* Force palette upload if needed */
  if (palettes_in_tmem != 1) {
    data_cache_hit_writeback(osd_pal + 256, 256 * 2);
    rdpq_tex_upload_tlut(osd_pal + 256, 0, 256);
    palettes_in_tmem = 1;
  }

  /* Configure RDP for CI4 sprites */
  rdpq_set_mode_standard();
  rdpq_mode_filter(FILTER_POINT);
  rdpq_mode_alphacompare(1);
  rdpq_mode_tlut(TLUT_RGBA16);
  rdpq_mode_combiner(RDPQ_COMBINER_TEX);

  extern UInt16 *SPRAM;
  SPR *spr_buf = (SPR *)SPRAM;
  int off_x = (N64_SCREEN_WIDTH - io.screen_w) / 2;
  int off_y = (N64_SCREEN_HEIGHT - 224) / 2;

  int last_block = -1;
  int last_pal = -1;

  for (int n = 63; n >= 0; n--) {
    SPR *spr = &spr_buf[n];
    int x, y, no, atr;

#ifdef BIG_ENDIAN_SYSTEM
    atr = ((spr->atr & 0xFF) << 8) | ((spr->atr >> 8) & 0xFF);
    y = ((((spr->y & 0xFF) << 8) | ((spr->y >> 8) & 0xFF)) & 1023) - 64;
    x = ((((spr->x & 0xFF) << 8) | ((spr->x >> 8) & 0xFF)) & 1023) - 32;
    no = (((spr->no & 0xFF) << 8) | ((spr->no >> 8) & 0xFF)) & 2047;
#else
    atr = spr->atr;
    y = (spr->y & 1023) - 64;
    x = (spr->x & 1023) - 32;
    no = spr->no & 2047;
#endif

    if (((atr >> 7) & 1) != bg)
      continue;

    int cgx = (atr >> 8) & 1;
    int cgy = (atr >> 12) & 3;
    cgy |= cgy >> 1;
    no = (no >> 1) & ~(cgx | (cgy * 2));

    int sw = (cgx + 1) * 16;
    int sh = (cgy + 1) * 16;
    if (y + sh <= Y1 || y >= Y2 + 1 || x + sw <= 0 || x >= 256)
      continue;

    int pal_idx = atr & 15;
    bool flip_x = (atr >> 11) & 1;
    bool flip_y = (atr >> 15) & 1;

    for (int gy = 0; gy <= cgy; gy++) {
      for (int gx = 0; gx <= cgx; gx++) {
        int block_no = no + (gy * 2) + gx;

        /* Linearize block if modified */
        int s_idx = block_no >> 3;
        int mask = 1 << (block_no & 7);
        if (vchanges[s_idx] & mask) {
          extern void sp2pixel(int no);
          sp2pixel(block_no);
          vchanges[s_idx] &= ~mask;
          data_cache_hit_writeback(VRAMS + (block_no * 128), 128);
        }

        int bx = flip_x ? (cgx - gx) : gx;
        int by = flip_y ? (cgy - gy) : gy;
        int dest_x = off_x + x + bx * 16;
        int dest_y = off_y + y + by * 16;

        /* Clip block */
        int t0 = 0;
        int bh = 16;
        if (dest_y < Y1 + off_y) {
          t0 = (Y1 + off_y) - dest_y;
          bh -= t0;
          dest_y = Y1 + off_y;
        }
        if (dest_y + bh > Y2 + 1 + off_y) {
          bh = (Y2 + 1 + off_y) - dest_y;
        }
        if (bh <= 0)
          continue;

        /* Skip upload if same as previous */
        if (block_no != last_block || pal_idx != last_pal) {
          surface_t block_surf =
              surface_make(VRAMS + (block_no * 128), FMT_CI4, 16, 16, 8);
          rdpq_tex_upload(TILE0, &block_surf,
                          &(rdpq_texparms_t){.palette = pal_idx});
          last_block = block_no;
          last_pal = pal_idx;
        }

        int t_start = flip_y ? (16 - t0 - bh) : t0;
        int x0 = dest_x, y0 = dest_y, x1 = dest_x + 16, y1 = dest_y + bh;
        if (flip_x) {
          int tmp = x0;
          x0 = x1;
          x1 = tmp;
        }
        if (flip_y) {
          int tmp = y0;
          y0 = y1;
          y1 = tmp;
        }

        rdpq_texture_rectangle(TILE0, x0, y0, x1, y1, 0, t_start);
      }
    }
  }
}

/*
 * Render frame using RDP hardware acceleration
 */
void osd_n64_render_frame_rdp(display_context_t disp) {
  if (!rdp_initialized || !disp)
    return;

  /* Reset palette tracking for each frame */
  palettes_in_tmem = -1;
}

/*
 * Check if RDP rendering is active and attached
 */
int osd_n64_rdp_is_active(void) {
  return rdp_initialized && rdpq_is_attached();
}

/*
 * Check if RDP rendering is available
 */
int osd_n64_rdp_is_available(void) { return rdp_initialized; }
