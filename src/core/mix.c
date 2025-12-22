#include "mix.h"

int mseq(UInt32 *rand_val) {
  if (*rand_val & 0x00080000) {
    *rand_val = ((*rand_val ^ 0x0004) << 1) + 1;
    return 1;
  } else {
    *rand_val <<= 1;
    return 0;
  }
}

void WriteBuffer_44K(char *buf, int ch, unsigned dwSize) {
  static UInt32 fixed_n[6] = {0, 0, 0, 0, 0, 0};
  UInt32 fixed_inc;
  static UInt32 k[6] = {0, 0, 0, 0, 0, 0};
  static UInt32 r[6];
  static UInt32 rand_val[6] = {
      0, 0, 0, 0, 0x51F631E4, 0x51F631E4}; // random seed for 'noise' generation
  UInt16 dwPos = 0;
  SInt32 vol;
  UInt32 Tp;
  static const char vol_tbl[32] = {0,  1,  1,  2,  2,  2,  3,  3,  4,  4,  5,
                                   5,  6,  7,  8,  9,  10, 11, 13, 15, 17, 19,
                                   21, 24, 27, 31, 35, 39, 44, 50, 56, 64};
  UInt16 lbal, rbal = 0;
  SChar sample;

  if (!(io.PSG[ch][PSG_DDA_REG] & PSG_DDA_ENABLE) ||
      io.psg_channel_disabled[ch]) {
    fixed_n[ch] = 0;
    if (buf)
      memset(buf, 0, dwSize);
    return;
  }

  if ((io.PSG[ch][PSG_DDA_REG] & PSG_DDA_DIRECT_ACCESS) ||
      io.psg_da_count[ch]) {
    static UInt32 da_index[6] = {0, 0, 0, 0, 0, 0};
    UInt16 index = da_index[ch] >> 16;
    fixed_inc = ((UInt32)(3580000 / 44100) << 16) / 0x1FF;

    lbal = ((((io.PSG[ch][5] >> 4) * 1.1) *
             (io.PSG[ch][4] & PSG_DDA_VOICE_VOLUME)) +
            (((io.PSG[ch][5] & 0x0F) * 1.1) *
             (io.PSG[ch][4] & PSG_DDA_VOICE_VOLUME))) /
           2;

    while ((dwPos < dwSize) && io.psg_da_count[ch]) {
      if (buf) {
        if ((sample = io.psg_da_data[ch][index] - 16) >= 0)
          sample++;
        *buf++ = (char)((SInt32)(sample * lbal) >> 6);
      }
      dwPos++;

      da_index[ch] += fixed_inc;
      da_index[ch] &= 0x3FFFFFF;
      if ((da_index[ch] >> 16) != index) {
        index = da_index[ch] >> 16;
        io.psg_da_count[ch]--;
      }
    }

    if ((dwPos != dwSize) &&
        (io.PSG[ch][PSG_DDA_REG] & PSG_DDA_DIRECT_ACCESS)) {
      if (buf)
        memset(buf, 0, dwSize - dwPos);
      return;
    }
  }

  if ((ch > 3) && (io.PSG[ch][7] & 0x80)) {
    UInt32 Np = (io.PSG[ch][7] & 0x1F);

    if (!buf) {
      /* Fast-forward noise generator */
      for (int i = 0; i < dwSize; i++) {
        k[ch] += 3000 + Np * 512;
        if (k[ch] >= 44100) {
          mseq(&rand_val[ch]);
          k[ch] -= (k[ch] / 44100) * 44100;
        }
      }
      return;
    }

    vol = max((io.psg_volume >> 3) & 0x1E, (io.psg_volume << 1) & 0x1E) +
          (io.PSG[ch][4] & PSG_DDA_VOICE_VOLUME) +
          max((io.PSG[ch][5] >> 3) & 0x1E, (io.PSG[ch][5] << 1) & 0x1E);
    if ((vol -= 60) < 0)
      vol = 0;
    vol = vol_tbl[vol];

    while (dwPos < dwSize) {
      k[ch] += 3000 + Np * 512;
      if (k[ch] >= 44100) {
        r[ch] = mseq(&rand_val[ch]);
        k[ch] -= (k[ch] / 44100) * 44100;
      }
      *buf++ = (signed char)((r[ch] ? 10 * 702 : -10 * 702) * vol / 256 / 16);
      dwPos++;
    }
  } else if ((Tp = (io.PSG[ch][PSG_FREQ_LSB_REG] +
                    (io.PSG[ch][PSG_FREQ_MSB_REG] << 8))) == 0) {
    if (buf)
      memset(buf, 0, dwSize);
  } else {
    fixed_inc = ((UInt32)(3580000 / 44100) << 16) / Tp;

    if (!buf) {
      /* Fast-forward phase accumulator */
      fixed_n[ch] += fixed_inc * dwSize;
      fixed_n[ch] &= 0x1FFFFF;
      io.PSG[ch][PSG_DATA_INDEX_REG] = fixed_n[ch] >> 16;
      return;
    }

    lbal = ((((io.PSG[ch][5] >> 4) * 1.1) *
             (io.PSG[ch][4] & PSG_DDA_VOICE_VOLUME)) +
            (((io.PSG[ch][5] & 0x0F) * 1.1) *
             (io.PSG[ch][4] & PSG_DDA_VOICE_VOLUME))) /
           2;

    while (dwPos < dwSize) {
      if ((sample = (io.wave[ch][io.PSG[ch][PSG_DATA_INDEX_REG]] - 16)) >= 0)
        sample++;
      *buf++ = (char)((SInt16)(sample * lbal) >> 6);
      dwPos++;

      fixed_n[ch] += fixed_inc;
      fixed_n[ch] &= 0x1FFFFF;
      io.PSG[ch][PSG_DATA_INDEX_REG] = fixed_n[ch] >> 16;
    }
  }
}

void WriteBuffer_22K(char *buf, int ch, unsigned dwSize) {
  WriteBuffer_44K(buf, ch, dwSize);
}
