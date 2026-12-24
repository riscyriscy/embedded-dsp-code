/* Chapter 6: the signal-presence gate (src/fm_gate.c) and the AGC lock test built from it and
 * lock_detector_t, run on the Chapter 10 loopback signal. */
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "check.h"
#include "fm_qformat.h"
#include "fm_loopback.h"
#include "fm_loops.h"
#include "fm_gate.h"
#include "fm_lock.h"
#include "../examples/loopback_init.c"
#include "fixture4.h"

#define NSYM  3000
#define NSAMP 12400

static uint8_t data[NSYM];
static int16_t raw[NSAMP];

static int16_t noise(int amp) {
    static uint32_t s = 12345u;
    s = s * 1664525u + 1013904223u;
    return (int16_t)((int)((s >> 9) % (2u * (uint32_t)amp + 1u)) - amp);
}

static signal_gate_t new_gate(void) {
    return (signal_gate_t){ .open_level = 1 << 18, .close_level = 1 << 17, .hang = 1920 };
}

int main(void) {
    /* gate: noise, then signal, then a short fade, then loss */
    signal_gate_t g = new_gate();
    int opened = 0;
    for (int n = 0; n < 20000; n++) opened += signal_gate_update(&g, noise(200));
    CHECK(opened == 0, "noise at -44 dBFS peak does not open the gate (%d samples)", opened);
    int first = -1;
    for (int n = 0; n < 4000; n++) if (signal_gate_update(&g, noise(8000)) && first < 0) first = n;
    CHECK(first >= 0 && first < 64, "a signal opens it within 64 samples (%d)", first);
    int closed = 0;
    for (int n = 0; n < 1000; n++) closed += !signal_gate_update(&g, noise(200));
    CHECK(closed == 0, "a fade shorter than the hang time does not close it");
    for (int n = 0; n < 4000; n++) signal_gate_update(&g, noise(8000));
    int gone = -1;
    for (int n = 0; n < 8000; n++) if (!signal_gate_update(&g, noise(200)) && gone < 0) gone = n;
    CHECK(gone >= 1920 && gone < 2500, "loss closes it after the hang time (%d samples)", gone);

    /* what the gate prevents: the AGC alone winds up to its limit on noise */
    fixture_t f = { .amp = 12000.0, .cfo_hz = 45.0, .phase0 = 0.7, .carrier_hz = FX_FS / 4.0, .delay_sym = 0.3 };
    qpsk_loopback_rx_t rx;
    loopback_reset(&rx, (float)f.carrier_hz);
    for (int n = 0; n < 60000; n++) qpsk_loopback_process_sample(&rx, noise(60), 0);
    CHECK(rx.agc.gain_q15 > 10 * 32768, "ungated, the gain climbs on noise (%.1f)", rx.agc.gain_q15 / 32768.0);
    loopback_reset(&rx, (float)f.carrier_hz);
    g = new_gate();
    for (int n = 0; n < 60000; n++) {
        int16_t x = noise(60);
        if (signal_gate_update(&g, x)) qpsk_loopback_process_sample(&rx, x, 0);
    }
    CHECK(rx.agc.gain_q15 == 32768 && rx.costas.freq == 0, "gated, gain and loops hold");

    /* AGC lock: not at the start, then declared once the gain has stopped moving */
    fx_make(&f, NSYM, NSAMP, data, raw);
    loopback_reset(&rx, (float)f.carrier_hz);
    gain_trend_t trend = { 0 };
    lock_detector_t agc_lock;
    lock_detector_init(&agc_lock, 2048, 400, 256);
    int lock_at = -1;
    int32_t gain_at_lock = 0;
    for (int n = 0; n < 12000; n++) {
        qpsk_loopback_process_sample(&rx, raw[n], 0);
        bool locked = lock_detector_update(&agc_lock, gain_trend_update(&trend, rx.agc.gain_q15));
        if (locked && lock_at < 0) { lock_at = n; gain_at_lock = rx.agc.gain_q15; }
    }
    printf("[agc    ] lock at sample %d, gain %.3f, gain at the end %.3f\n",
           lock_at, gain_at_lock / 32768.0, rx.agc.gain_q15 / 32768.0);
    CHECK(lock_at > 1000 && lock_at < 6000, "AGC lock declared after the ramp (%d)", lock_at);
    CHECK(abs(gain_at_lock - rx.agc.gain_q15) < rx.agc.gain_q15 / 20, "gain at lock is within 5%% of where it ends");
    TEST_DONE("test_gate");
}
