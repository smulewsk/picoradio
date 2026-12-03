#pragma once
/*
 * S/PDIF (IEC 60958, consumer) encoder: 16-bit stereo frames -> biphase-mark cells.
 * Pure C, no hardware: used by spdif.c and by the host test.
 *
 * One frame = two 32-slot subframes (left = channel A, right = channel B).
 * Every slot becomes 2 cells (64 cells per subframe, 128 per frame), packed
 * MSB first into 4 words for the PIO, which shifts out one cell per cycle.
 *
 * Subframe slots: 0-3 preamble, 4-11 aux + low bits (0), 12-27 the 16-bit
 * sample (LSB first), 28 V (valid = 0), 29 U (0), 30 C (channel status),
 * 31 P (even parity over slots 4-31). Even parity makes every subframe end
 * at the level it started, so subframes always start low and the preambles
 * have one fixed form.
 */
#include <stdint.h>

#define SPDIF_WORDS_PER_FRAME 4
#define SPDIF_BLOCK 192                         /* frames per channel-status block */

/* preambles for a subframe starting after a low cell */
#define SPDIF_PRE_B 0xE8u                       /* 11101000: left, first frame of a block */
#define SPDIF_PRE_M 0xE2u                       /* 11100010: left */
#define SPDIF_PRE_W 0xE4u                       /* 11100100: right */

typedef struct {
    uint8_t cells[2][16];                       /* [start level][nibble] -> 8 cells, MSB first */
    uint8_t end[2][16];                         /* level after the nibble */
    uint8_t cs[SPDIF_BLOCK / 8];                /* channel status, 192 bits, LSB first */
    uint32_t frame;                             /* position in the block */
} spdif_enc_t;

static inline void spdif_enc_init(spdif_enc_t *e) {
    for (int lvl0 = 0; lvl0 < 2; lvl0++)
        for (int nib = 0; nib < 16; nib++) {
            unsigned lvl = (unsigned)lvl0, cells = 0;
            for (int b = 0; b < 4; b++) {                 /* time order: bit 0 first */
                lvl ^= 1u;                                /* transition at every slot start */
                unsigned c1 = lvl;
                if ((nib >> b) & 1) lvl ^= 1u;            /* a 1 also flips in the middle */
                cells = (cells << 2) | (c1 << 1) | lvl;
            }
            e->cells[lvl0][nib] = (uint8_t)cells;
            e->end[lvl0][nib] = (uint8_t)lvl;
        }
    for (int i = 0; i < SPDIF_BLOCK / 8; i++) e->cs[i] = 0;
    e->cs[0] = 0x04;                            /* consumer, PCM audio, copying permitted */
    e->frame = 0;
}

/* channel status byte 3: sample rate (bits 24-27) */
static inline void spdif_enc_set_rate(spdif_enc_t *e, uint32_t hz) {
    uint8_t code = 0x01;                        /* "not indicated" */
    if (hz == 44100) code = 0x00;
    else if (hz == 48000) code = 0x02;
    else if (hz == 32000) code = 0x03;
    else if (hz == 88200) code = 0x08;
    else if (hz == 96000) code = 0x0A;
    e->cs[3] = code;
}

static inline void spdif_enc_sub(const spdif_enc_t *e, uint32_t *out, int16_t sample,
                                 uint8_t pre, unsigned cbit) {
    uint32_t d = (uint32_t)(uint16_t)sample << 8;        /* bit k of d = slot 4 + k */
    d |= (uint32_t)(cbit & 1u) << 26;                    /* slot 30: C */
    if (__builtin_parity(d)) d |= 1u << 27;              /* slot 31: P (even parity) */
    unsigned lvl = 0;                                    /* every preamble ends low */
    uint32_t w0 = (uint32_t)pre << 24, w1 = 0;
    for (int n = 0; n < 7; n++) {
        unsigned nib = (d >> (4 * n)) & 0xFu;
        uint32_t c = e->cells[lvl][nib];
        lvl = e->end[lvl][nib];
        if (n < 3) w0 |= c << (16 - 8 * n);
        else w1 |= c << (24 - 8 * (n - 3));
    }
    out[0] = w0;
    out[1] = w1;
}

/* one stereo frame ((R << 16) | L, as in the I2S buffers) -> 4 words */
static inline void spdif_enc_frame(spdif_enc_t *e, uint32_t lr, uint32_t *out) {
    unsigned c = (e->cs[e->frame >> 3] >> (e->frame & 7)) & 1u;
    spdif_enc_sub(e, out, (int16_t)(lr & 0xFFFF), e->frame == 0 ? SPDIF_PRE_B : SPDIF_PRE_M, c);
    spdif_enc_sub(e, out + 2, (int16_t)(lr >> 16), SPDIF_PRE_W, c);
    if (++e->frame == SPDIF_BLOCK) e->frame = 0;
}
