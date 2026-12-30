/*
 * Host-side test of the receive stream through a long epoch (no hardware, host
 * gcc).
 *
 * The real FPGA driver fills the raw ring, and the real receive and spectrum
 * code reads it block by block, as radio_block_cb does. The stand-ins are the
 * GPIO port the bus runs on, the filters and demodulators behind the raw
 * reader, and the scheduler. A spectrum frame is what sends a packet to the
 * host, so when the frames stop here, the host hears nothing from the base.
 *
 * An epoch starts on the return from TX or on a sample rate change and lasts
 * until the next one. On a radio that only receives, its sample count passes
 * 2^31 after 3 h 6 min at 192 kHz. The test moves the count to just short of
 * 2^31, and later of 2^32, and ticks across.
 */

#include <stdio.h>

/* Included, not linked: the test moves the driver's sample count (s_raw). */
#include "../Devices/drv_fpga.c"

#include "app_event.h"
#include "app_scheduler.h"
#include "sdr_agc.h"
#include "sdr_am.h"
#include "sdr_audio_eq.h"
#include "sdr_audio_resample.h"
#include "sdr_cw.h"
#include "sdr_nb.h"
#include "sdr_nbfm.h"
#include "sdr_notch.h"
#include "sdr_nr.h"
#include "sdr_resample.h"
#include "sdr_rx.h"
#include "sdr_spectrum.h"
#include "sdr_squelch.h"
#include "sdr_ssb.h"
#include "sdr_wfm.h"

#define BLOCKS_PER_S      (BOARD_AUDIO_SAMPLE_RATE_HZ / DRV_CODEC_BLOCK_FRAMES)
#define BLOCKS_PER_FRAME  (SDR_SPECTRUM_PERIOD_MS * BLOCKS_PER_S / 1000u)
/* Blocks run before a wrap point, so that the wrap falls inside a run. */
#define BLOCKS_BEFORE     64u

GPIO_TypeDef g_test_gpioe;

static int s_failures;

static void check(int cond, const char *what, unsigned rate_khz) {
    if (!cond) {
        printf("FAIL at %u kHz: %s\n", rate_khz, what);
        s_failures++;
    }
}

/* --- stand-ins for the platform and the scheduler ----------------------- */

int Bsp_Exti_Register(uint16_t pin, BspExtiHandlerFn fn, void *ctx) {
    (void)pin;
    (void)fn;
    (void)ctx;
    return 0;
}

void Bsp_Iwdg_Kick(void) {}

void Bsp_Time_DelayMs(uint32_t ms) {
    (void)ms;
}

/* Only errors are compiled in. The code under test should log none. */
static unsigned s_errors_logged;

int Bsp_Log_Print(BspLogLevel level, const char *tag, const char *fmt, ...) {
    (void)level;
    (void)tag;
    (void)fmt;
    s_errors_logged++;
    return 0;
}

int App_Event_NotifyRxCfg(const SdrRxCfg *cfg) {
    (void)cfg;
    return 0;
}

static AppSchedulerTaskFn  s_spectrum_task;
static AppSchedulerEventFn s_spectrum_calc;
static bool                s_calc_pending;
static uint32_t            s_frames;

int App_Scheduler_Add(AppSchedulerTaskFn fn, uint32_t period_ms) {
    (void)period_ms;
    s_spectrum_task = fn;
    return 0;
}

int App_Scheduler_AddEvent(AppSchedulerEventFn fn, AppSchedulerEvent ev) {
    if (ev == APP_SCHED_EV_SPECTRUM_CALC) {
        s_spectrum_calc = fn;
    }
    return 0;
}

void App_Scheduler_Notify(AppSchedulerEvent ev) {
    if (ev == APP_SCHED_EV_SPECTRUM_CALC) {
        s_calc_pending = true;
    } else if (ev == APP_SCHED_EV_SPECTRUM_READY) {
        s_frames++;
    }
}

/* --- stand-ins for the DSP behind the raw reader ------------------------ */

/* Every byte the FPGA sends on a tick is the tick number, so a sample carries
 * the tick it was taken on in its top byte. */
static uint32_t s_newest_tick;

void Sdr_NB_Process(const Sdr_IQ_Data *iq) {
    s_newest_tick =
        (uint32_t)(int32_t)(iq->i[iq->size - 1u] * 2147483648.0f) >> 24;
}

Sdr_IQ_Data Sdr_Decimate_Process(Sdr_IQ_Data data) {
    data.size = SDR_AUDIO_BLOCK_12K;
    return data;
}

void Sdr_Resample_SetRates(uint32_t src_rate_hz, uint32_t dst_rate_hz) {
    (void)src_rate_hz;
    (void)dst_rate_hz;
}

uint32_t Sdr_Audio_Interp_Process(SdrAudioInterp *r, const float *in,
                                  uint32_t in_size, float *out) {
    (void)r;
    (void)in;
    for (uint32_t n = 0u; n < 2u * in_size; ++n) {
        out[n] = 0.0f;
    }
    return 2u * in_size;
}

uint32_t Sdr_Audio_Decim_Process(SdrAudioDecim *d, const float *in,
                                 uint32_t in_size, float *out) {
    (void)d;
    (void)in;
    (void)out;
    return in_size / 2u;
}

#define STUB_DEMOD(name)                                \
    void name(const Sdr_IQ_Data *data, float *audio) {  \
        (void)data;                                     \
        (void)audio;                                    \
    }
STUB_DEMOD(Sdr_LSB_Demod)
STUB_DEMOD(Sdr_USB_Demod)
STUB_DEMOD(Sdr_CW_Demod)
STUB_DEMOD(Sdr_AM_Demod)
STUB_DEMOD(Sdr_SAM_Demod)
STUB_DEMOD(Sdr_NBFM_Demod)
STUB_DEMOD(Sdr_WFM_Demod)

#define STUB_AUDIO(name)                        \
    void name(float *samples, uint32_t size) {  \
        (void)samples;                          \
        (void)size;                             \
    }
STUB_AUDIO(Sdr_Notch_Process)
STUB_AUDIO(Sdr_NR_Process)
STUB_AUDIO(Sdr_AGC_Process)
STUB_AUDIO(Sdr_Squelch_Process)

void Sdr_AudioEq_Process(SdrAudioEqProfile profile, float *samples,
                         uint32_t size) {
    (void)profile;
    (void)samples;
    (void)size;
}

void Sdr_Audio_Decim_Init(SdrAudioDecim *d, float32_t *state) {
    (void)d;
    (void)state;
}

void Sdr_Audio_Decim_Reset(SdrAudioDecim *d) {
    (void)d;
}

void Sdr_Audio_Interp_Init24To48(SdrAudioInterp *r, float32_t *state) {
    (void)r;
    (void)state;
}

void Sdr_Audio_Interp_Init12To24(SdrAudioInterp *r, float32_t *state) {
    (void)r;
    (void)state;
}

void Sdr_Audio_Interp_Reset(SdrAudioInterp *r) {
    (void)r;
}

float Sdr_SSB_Get_Rx_Level_Db(void) {
    return 0.0f;
}

float Sdr_CW_Get_Rx_Level_Db(void) {
    return 0.0f;
}

/* --- the radio, one I2S block at a time --------------------------------- */

static uint32_t s_tick;
static uint32_t s_block;
static int64_t  s_epoch_age; /* samples past the first valid one */

/* 64 FPGA ticks, then what radio_block_cb does with them, then the main loop.
 * Returns true when the block brought receive audio. */
static bool run_block(bool rx) {
    static float audio[DRV_CODEC_BLOCK_FRAMES];
    uint32_t     from = s_raw.wr_total;
    bool         got  = false;

    for (uint32_t t = 0u; t < DRV_CODEC_BLOCK_FRAMES; ++t) {
        g_test_gpioe.IDR = s_tick++ & 0xFFu;
        Drv_Fpga_Service();
    }
    s_epoch_age += s_raw.wr_total - from;

    if (rx) {
        got = Sdr_Rx_Process(audio, DRV_CODEC_BLOCK_FRAMES);
    }
    Sdr_Spectrum_Process();

    if (++s_block % BLOCKS_PER_FRAME == 0u) {
        s_spectrum_task();
    }
    if (s_calc_pending) {
        s_calc_pending = false;
        s_spectrum_calc();
    }
    return got;
}

typedef struct {
    uint32_t audio;      /* blocks that brought audio */
    uint32_t frames;     /* spectrum frames, each a packet to the host */
    uint32_t oldest;     /* age in ticks of the newest sample, worst block */
} Run;

static Run run_rx(uint32_t blocks) {
    Run      run    = { 0u, 0u, 0u };
    uint32_t frames = s_frames;

    for (uint32_t b = 0u; b < blocks; ++b) {
        if (run_block(true)) {
            uint32_t age = (s_tick - 1u - s_newest_tick) & 0xFFu;

            run.audio++;
            if (age > run.oldest) {
                run.oldest = age;
            }
        }
    }
    run.frames = s_frames - frames;
    return run;
}

/* One second of receive in which nothing may be missing. */
static void check_second(const char *what, unsigned rate_khz) {
    Run run = run_rx(BLOCKS_PER_S);

    if (run.audio != BLOCKS_PER_S || run.frames < BLOCKS_PER_S / BLOCKS_PER_FRAME) {
        printf("%u kHz, %s: %u of %u audio blocks, %u spectrum frames\n",
               rate_khz, what, (unsigned)run.audio, (unsigned)BLOCKS_PER_S,
               (unsigned)run.frames);
    }
    check(run.audio == BLOCKS_PER_S, "receive audio stopped", rate_khz);
    check(run.frames >= BLOCKS_PER_S / BLOCKS_PER_FRAME,
          "spectrum frames to the host stopped", rate_khz);
    check(run.oldest < 2u * DRV_CODEC_BLOCK_FRAMES,
          "the reader fell behind the FPGA", rate_khz);
}

/* Start counting the age of the epoch that has just begun. Called within the
 * first ring of samples, while valid_from is still where the epoch began. */
static void mark_epoch(void) {
    s_epoch_age = (int32_t)(s_raw.wr_total - s_raw.valid_from);
}

/* Move the epoch forward to BLOCKS_BEFORE blocks short of age, then receive for
 * a second across it. Whole rings, so the ring index still fits the count. */
static void cross(int64_t age, const char *what, unsigned rate_khz) {
    uint32_t block = DRV_CODEC_BLOCK_FRAMES * s_state.m_samples;
    uint32_t skip  = (uint32_t)(age - BLOCKS_BEFORE * block - s_epoch_age) &
                    ~(DRV_FPGA_RAW_WINDOW_SAMPLES - 1u);

    s_raw.wr_total += skip;
    s_epoch_age    += skip;

    check(s_epoch_age < age, "test set-up: started past the wrap", rate_khz);
    check_second(what, rate_khz);
    check(s_epoch_age > age, "test set-up: never reached the wrap", rate_khz);
}

static void test_rate(uint8_t fftdec) {
    SdrRxCfg cfg      = { SDR_MOD_USB, 150, 2900, fftdec };
    unsigned rate_khz = 384u >> fftdec;
    uint32_t mute     = DRV_FPGA_RX_MUTE_MS * BLOCKS_PER_S / 1000u;
    uint32_t quiet    = 0u;

    /* As at boot: the driver starts at its default rate and the first tick
     * moves it to the requested one, which starts an epoch. */
    (void)Drv_Fpga_Init(0);
    Drv_Fpga_SetSampleRate(fftdec);
    Sdr_Rx_Init();
    Sdr_Spectrum_Init();
    Sdr_Rx_SetConfig(&cfg);
    Sdr_Spectrum_SetModulation(cfg.rx_mode);
    Sdr_Spectrum_SetFilter(cfg.filter_low_hz, cfg.filter_high_hz);

    (void)run_rx(1u);
    check(s_state.fftdec == fftdec, "sample rate", rate_khz);
    mark_epoch();
    (void)run_rx(4u);
    check_second("after the rate change", rate_khz);
    cross(1ll << 31, "past 2^31 samples", rate_khz);
    cross(1ll << 32, "past 2^32 samples", rate_khz);

    /* A transmission starts a new epoch on the way back. The receiver stays
     * quiet for the mute time, then runs, and must not stop at 2^31 again. */
    Drv_Fpga_SetTxActive(1);
    Sdr_Spectrum_SetTxMode(true);
    for (uint32_t b = 0u; b < BLOCKS_PER_S / 10u; ++b) {
        (void)run_block(false);
    }
    Drv_Fpga_SetTxActive(0);
    Sdr_Spectrum_SetTxMode(false);
    (void)run_rx(1u);
    mark_epoch();
    while (quiet < BLOCKS_PER_S && !run_block(true)) {
        quiet++;
    }
    check(quiet + 1u >= mute && quiet <= mute + 2u,
          "receive starts when the mute after TX ends", rate_khz);
    check_second("after TX", rate_khz);
    cross(1ll << 31, "past 2^31 samples after TX", rate_khz);
}

int main(void) {
    for (uint8_t fftdec = 0u; fftdec <= DRV_FPGA_FFTDEC_MAX; ++fftdec) {
        test_rate(fftdec);
    }

    if (s_errors_logged != 0u) {
        printf("FAIL: the firmware logged %u errors\n", s_errors_logged);
        s_failures++;
    }

    if (s_failures != 0) {
        printf("%d FAILURES\n", s_failures);
        return 1;
    }
    printf("test_rx_stream OK\n");
    return 0;
}
