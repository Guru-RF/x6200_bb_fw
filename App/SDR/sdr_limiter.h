#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Look-ahead peak limiter for the TX audio path. Runs in the audio ISR at
 * BOARD_AUDIO_SAMPLE_RATE_HZ, in place, on blocks of any size; one shared state
 * for the AM and NBFM modulators, reset on TX mode change and on leaving TX. */
void Sdr_Limiter_Init(void);
void Sdr_Limiter_Reset(void);
void Sdr_Limiter_Process(float *audio, uint32_t size);

/* Maximum |input| since the previous call, in dB; clears the accumulator and
 * the freshness flag.  Returns false when no block ran since the previous call
 * (or reset); on true writes the dB level, with the floor for a zero peak. */
bool Sdr_Limiter_GetPeakHoldDb(float *db);