/*
 * Optical audio output (S/PDIF, IEC 60958 consumer) on a TOSLINK transmitter.
 *
 * The I2S DMA IRQ hands every block it starts (music or silence) to
 * spdif_queue(). Two DMA channels play two small encoded buffers in turn;
 * when one finishes, its IRQ encodes the next BLOCK_FRAMES frames from that
 * queue. The S/PDIF PIO uses the same clock divider as the I2S PIO (128
 * cycles per frame each), so both outputs run at exactly the same rate and
 * the optical output stays a few milliseconds behind the analog one.
 *
 * An audio buffer goes back to the decoder only when both outputs are done
 * with it (audio_buf_t.refs, see audio_i2s.c).
 */
#include "spdif.h"
#include "spdif_enc.h"
#include "audio_i2s.h"
#include "config.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/clocks.h"
#include "spdif.pio.h"
#include <stdio.h>

#define BLOCK_FRAMES 96                 /* frames per DMA buffer: 2 ms at 48 kHz */
#define SPDIF_DMA_IRQ DMA_IRQ_1         /* shared with the I2S DMA (same core) */
#define QLEN 8

static PIO s_pio;
static uint s_sm;
static int s_dma[2] = { -1, -1 };
static uint32_t s_buf[2][BLOCK_FRAMES * SPDIF_WORDS_PER_FRAME];
static spdif_enc_t s_enc;
static bool s_on;

typedef struct { const uint32_t *data; uint32_t frames; struct audio_buf *owner; } src_t;
static src_t s_q[QLEN];
static volatile uint8_t s_qhead, s_qtail;      /* written by the I2S IRQ / read here */
static uint32_t s_pos;                          /* frame position in s_q[s_qtail] */

bool spdif_active(void) { return s_on; }

bool spdif_queue(const uint32_t *data, uint32_t frames, struct audio_buf *owner) {
    uint8_t next = (uint8_t)((s_qhead + 1) % QLEN);
    if (!s_on || next == s_qtail) return false;
    s_q[s_qhead] = (src_t){ data, frames, owner };
    s_qhead = next;
    return true;
}

/* encodes the next BLOCK_FRAMES frames; silence when nothing is queued */
static void fill(uint32_t *out, BaseType_t *woken) {
    for (int i = 0; i < BLOCK_FRAMES; i++) {
        uint32_t lr = 0;
        while (s_qtail != s_qhead) {
            src_t *s = &s_q[s_qtail];
            if (s_pos < s->frames) {
                lr = s->data[s_pos++];
                break;
            }
            if (s->owner) audio_buf_done(s->owner, woken);
            s_qtail = (uint8_t)((s_qtail + 1) % QLEN);
            s_pos = 0;
        }
        spdif_enc_frame(&s_enc, lr, out + i * SPDIF_WORDS_PER_FRAME);
    }
}

static void __isr spdif_dma_irq(void) {
    BaseType_t woken = pdFALSE;
    for (int k = 0; k < 2; k++) {
        if (s_dma[k] < 0 || !dma_irqn_get_channel_status(1, s_dma[k])) continue;
        dma_irqn_acknowledge_channel(1, s_dma[k]);
        /* the other channel plays now; refill this one for its next turn */
        fill(s_buf[k], &woken);
        dma_channel_set_read_addr(s_dma[k], s_buf[k], false);
        dma_channel_set_trans_count(s_dma[k], BLOCK_FRAMES * SPDIF_WORDS_PER_FRAME, false);
    }
    portYIELD_FROM_ISR(woken);
}

void spdif_set_rate(uint32_t sample_rate) {
    if (!s_on) return;
    float div = (float)clock_get_hz(clk_sys) / (float)(sample_rate * 128u);   /* 1 cycle per cell */
    pio_sm_set_clkdiv(s_pio, s_sm, div);
    spdif_enc_set_rate(&s_enc, sample_rate);
}

void spdif_init(uint32_t sample_rate) {
    uint offset;
    if (!pio_claim_free_sm_and_add_program(&spdif_program, &s_pio, &s_sm, &offset)) {
        printf("[spdif] no free PIO state machine, optical output off\n");
        return;
    }
    spdif_program_init(s_pio, s_sm, offset, PIN_SPDIF);
    spdif_enc_init(&s_enc);
    s_on = true;
    spdif_set_rate(sample_rate);

    BaseType_t dummy = pdFALSE;
    for (int k = 0; k < 2; k++) {
        fill(s_buf[k], &dummy);
        s_dma[k] = dma_claim_unused_channel(true);
    }
    for (int k = 0; k < 2; k++) {
        dma_channel_config c = dma_channel_get_default_config(s_dma[k]);
        channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
        channel_config_set_read_increment(&c, true);
        channel_config_set_write_increment(&c, false);
        channel_config_set_dreq(&c, pio_get_dreq(s_pio, s_sm, true));
        channel_config_set_chain_to(&c, s_dma[1 - k]);        /* ping-pong */
        dma_channel_configure(s_dma[k], &c, &s_pio->txf[s_sm], s_buf[k],
                              BLOCK_FRAMES * SPDIF_WORDS_PER_FRAME, false);
        dma_irqn_set_channel_enabled(1, s_dma[k], true);
    }
    irq_add_shared_handler(SPDIF_DMA_IRQ, spdif_dma_irq, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
    irq_set_enabled(SPDIF_DMA_IRQ, true);
    pio_sm_set_enabled(s_pio, s_sm, true);
    dma_channel_start(s_dma[0]);
    printf("[spdif] optical output on GP%d\n", PIN_SPDIF);
}
