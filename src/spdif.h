#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Optical (S/PDIF / TOSLINK) output on PIN_SPDIF, alongside the I2S output.
 * Driven by audio_i2s.c: it runs in lockstep with the I2S output and plays
 * exactly the same samples (after the volume). */

struct audio_buf;

/* Called by audio_init() on the audio core when the setting is on. */
void spdif_init(uint32_t sample_rate);
void spdif_set_rate(uint32_t sample_rate);   /* with the I2S rate */
bool spdif_active(void);

/* From the I2S DMA IRQ: the block that starts playing now (owner = NULL for
 * silence). Returns false if it could not be queued (then the owner is not held). */
bool spdif_queue(const uint32_t *data, uint32_t frames, struct audio_buf *owner);
