/* Chapter 10 algorithm check: the digital-loopback QPSK receiver (fm_loopback.c) driven by a generated
 * test signal at 4 samples/symbol. The book does not print raw_samples[], carrier_hz or the amplitude, so
 * the fixture is in tests/fixture4.h. It is an algorithm check, as the book says: not a bit-exact vector.
 * Symbol alignment between the transmitted data and the decisions is found once per run by trying each
 * candidate latency (what a preamble does in a real link); the decoder itself sees no transmitted data. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include "check.h"
#include "fm_qformat.h"
#include "fm_loopback.h"
#include "fm_loops.h"
#include "../examples/loopback_init.c"   /* loopback_reset(), the Chapter 6 gains, the generated taps */
#include "fixture4.h"

#define MAXSYM     4000
#define SCORE_FROM 400            /* decisions before this are acquisition; BER is scored after it */

static uint8_t data[MAXSYM];
static int16_t raw[MAXSYM * 4 + 400];

typedef struct { uint32_t errs, bits; int off; int32_t agc_gain, costas_freq, mu; } score_t;

static score_t run_at(const fixture_t *f, int nsym, int off, int loops) {
    qpsk_loopback_rx_t rx; loopback_reset(&rx, (float)f->carrier_hz);
    if (loops == 0) { rx.agc.attack_shift = rx.agc.release_shift = 30; rx.costas.kp = rx.costas.ki = 0;
                      rx.timing_loop.kp = rx.timing_loop.ki = 0; }
    if (loops == 2) { rx.timing_loop.kp = rx.timing_loop.ki = 0; }          /* timing loop off only */
    for (int n = 0; n < nsym * 4 + 400; n++) {
        uint32_t before = rx.symbols_processed;
        int k = (int)before - off;
        if (k >= nsym - 8) break;
        qpsk_loopback_process_sample(&rx, raw[n], (k >= 0) ? data[k] : 0);
        if (rx.symbols_processed != before && rx.symbols_processed == SCORE_FROM) rx.ber = (ber_counter_t){ 0, 0 };
    }
    return (score_t){ rx.ber.bit_errors, rx.ber.bits_tested, off, rx.agc.gain_q15, rx.costas.freq, rx.mu };
}

static score_t score(fixture_t f, int nsym, int loops) {
    fx_make(&f, nsym, nsym * 4 + 400, data, raw);
    score_t best = { 0xFFFFFFFFu, 0, -1, 0, 0, 0 };
    for (int off = 0; off < 16; off++) { score_t s = run_at(&f, nsym, off, loops); if (s.errs < best.errs) best = s; }
    return best;
}

int main(void) {
    const double w = 4294967296.0 / (2.0 * M_PI);
    CHECK(costas.kp == 138447566 && costas.ki == 923295, "Chapter 6 gains at Kd = 16800, 4 sps: kp %d ki %d", costas.kp, costas.ki);
    CHECK_NEAR(costas.kp, 0.05192 * w / 16800.0 * 65536.0, 0.5, "kp closed form");
    CHECK_NEAR(costas.ki, 0.001385 * w / (16800.0 * 4.0) * 65536.0, 0.5, "ki closed form");
    fixture_t base = { .amp = 16384.0, .cfo_hz = 45.0, .phase0 = 0.7, .carrier_hz = FX_FS / 4.0, .delay_sym = 0.3, .clock_ppm = 0.0 };

    /* 0. No error floor: AGC held at 1.0, all loops off, carrier phase and timing aligned by hand,
     *    2000 symbols. The old 2-samples/symbol real input failed this (about 0.5% of bits). */
    fixture_t clean = base; clean.cfo_hz = 0.0; clean.delay_sym = 0.5; clean.phase0 = 2.0 * M_PI * 0.25 * 4.0 * clean.delay_sym;
    score_t s0 = score(clean, 2000, 0);
    printf("[sanity ] loops off, aligned by hand: %u/%u bit errors\n", s0.errs, s0.bits);
    CHECK(s0.bits > 3000 && s0.errs == 0, "no error floor: %u/%u", s0.errs, s0.bits);

    /* 1. The algorithm check: fractional timing offsets, carrier offsets and phases, 2000 symbols each,
     *    every loop running from a cold start. */
    typedef struct { double amp, cfo, ph, delay; } cfg_t;
    const cfg_t cfgs[] = { {16384, 45, 0.7, 0.30}, {16384, -45, 0.7, 0.30}, {16384, 45, 0.1, 0.00}, {16384, 20, 2.0, 0.62},
                           {16384, 0, 1.0, 0.85}, {12000, 30, 1.3, 0.45}, {16384, 60, 0.7, 0.15} };
    for (size_t i = 0; i < sizeof cfgs / sizeof cfgs[0]; i++) {
        fixture_t f = base; f.amp = cfgs[i].amp; f.cfo_hz = cfgs[i].cfo; f.phase0 = cfgs[i].ph; f.delay_sym = cfgs[i].delay;
        score_t s = score(f, 2000, 1);
        double want = cfgs[i].cfo / FX_FS * 4294967296.0;
        printf("[chain  ] amp %5.0f cfo %+5.1f Hz phase %.1f delay %.2f sym: %u/%u bit errors, AGC gain %.2f, costas.freq %d (ideal %.0f), mu %d\n",
               cfgs[i].amp, cfgs[i].cfo, cfgs[i].ph, cfgs[i].delay, s.errs, s.bits, s.agc_gain / 32768.0, s.costas_freq, want, s.mu);
        CHECK(s.errs == 0, "%u/%u bit errors at amp %.0f cfo %.0f phase %.1f delay %.2f", s.errs, s.bits, cfgs[i].amp, cfgs[i].cfo, cfgs[i].ph, cfgs[i].delay);
        CHECK(s.agc_gain > 32768 / 4 && s.agc_gain < 32768 * 4, "AGC gain %d is railed or implausible", s.agc_gain);
        CHECK(fabs(s.costas_freq - want) <= 5.0 / FX_FS * 4294967296.0, "Costas freq %d is more than 5 Hz from ideal %.0f", s.costas_freq, want);
    }

    /* 2. Sample-clock offset: 200 ppm over 4000 symbols drifts the timing by 0.8 symbol, so the timing loop
     *    has to slip a sample at least once (mu wraps) without losing a bit. */
    fixture_t drift = base; drift.clock_ppm = 200.0;
    score_t s2 = score(drift, 4000, 1);
    printf("[drift  ] 200 ppm sample clock, 4000 symbols: %u/%u bit errors, mu %d\n", s2.errs, s2.bits, s2.mu);
    CHECK(s2.errs == 0, "drift: %u/%u", s2.errs, s2.bits);

    /* 3. Negative control: the same fixture with the timing loop off. At this delay the receiver's first
     *    decision instants sit half a symbol from the eye's centre; the loop moves them, nothing else does. */
    fixture_t late = base; late.delay_sym = 0.0; late.cfo_hz = 45.0;
    score_t s3 = score(late, 2000, 2), s3on = score(late, 2000, 1);
    printf("[control] delay 0.00 sym, timing loop off: %u/%u bit errors; on: %u/%u\n", s3.errs, s3.bits, s3on.errs, s3on.bits);
    CHECK(s3.errs > 10 * (s3on.errs + 1), "timing loop matters: off %u, on %u", s3.errs, s3on.errs);
    TEST_DONE("test_chain");
}
