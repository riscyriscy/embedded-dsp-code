/* Chapter 6: the bring-up state machine (src/fm_bringup.c) on the Chapter 10 loopback signal:
 * noise, a burst of signal, noise again and a second burst. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "check.h"
#include "fm_qformat.h"
#include "fm_loopback.h"
#include "fm_loops.h"
#include "fm_bringup.h"
#include "../examples/loopback_init.c"
#include "fixture4.h"

#define NSYM   3000
#define NSAMP  (NSYM * 4)
#define QUIET  6000
#define TOTAL  (QUIET + NSAMP + QUIET + NSAMP + QUIET)
#define START1 QUIET
#define START2 (QUIET + NSAMP + QUIET)

static uint8_t data[NSYM];
static int16_t burst[NSAMP], raw[TOTAL];
static const char *const name[] = { "NO_SIGNAL", "AGC", "TIMING", "CARRIER", "TRACKING" };

typedef struct { uint32_t errs[2], bits[2]; int at[2][5]; int changes; } run_t;

static run_t run(int lat, bool show) {
    qpsk_loopback_rx_t rx; loopback_reset(&rx, 9600.0f);
    rx_bringup_t b; rx_bringup_init(&b, &rx);
    run_t r; memset(&r, 0, sizeof r);
    for (int k = 0; k < 2; k++) for (int s = 0; s < 5; s++) r.at[k][s] = -1;
    rx_state_t was = b.state;
    for (int n = 0; n < TOTAL; n++) {
        int k = n >= START2 ? 1 : 0, rel = n - (k ? START2 : START1);
        int sym = rel / 4 - lat;
        uint8_t tx = (rel >= 0 && sym >= 0 && sym < NSYM) ? data[sym] : 0;
        rx_state_t now = rx_bringup_sample(&b, raw[n], tx);
        if (now != was) {
            r.changes++;
            if (show) printf("[bringup] burst %d, sample %6d: %s\n", k + 1, rel, name[now]);
            if (rel >= 0 && r.at[k][now] < 0) r.at[k][now] = rel;
            if (now == RX_TRACKING) rx.ber = (ber_counter_t){ 0, 0 };
            was = now;
        }
        if (now == RX_TRACKING && rel == NSAMP - 40) { r.errs[k] = (uint32_t)rx.ber.bit_errors; r.bits[k] = (uint32_t)rx.ber.bits_tested; }
    }
    return r;
}

int main(void) {
    fixture_t f = { .amp = 12000.0, .cfo_hz = 45.0, .phase0 = 0.7, .carrier_hz = 9600.0, .delay_sym = 0.3 };
    fx_make(&f, NSYM, NSAMP, data, burst);
    uint32_t s = 12345u;
    for (int n = 0; n < TOTAL; n++) { s = s * 1664525u + 1013904223u; raw[n] = (int16_t)((int)((s >> 9) % 121u) - 60); }
    for (int n = 0; n < NSAMP; n++) raw[START1 + n] = raw[START2 + n] = burst[n];

    run_t best = run(0, false);
    for (int lat = 1; lat < 24; lat++) {
        run_t r = run(lat, false);
        for (int k = 0; k < 2; k++) if (r.errs[k] < best.errs[k]) { best.errs[k] = r.errs[k]; best.bits[k] = r.bits[k]; }
    }
    run_t shown = run(0, true);
    for (int k = 0; k < 2; k++) {
        printf("[bringup] burst %d: %u bit errors in %u bits while tracking\n", k + 1, (unsigned)best.errs[k], (unsigned)best.bits[k]);
        CHECK(shown.at[k][RX_AGC] >= 0 && shown.at[k][RX_AGC] < 64, "gate opens at once (%d)", shown.at[k][RX_AGC]);
        CHECK(shown.at[k][RX_TIMING] > shown.at[k][RX_AGC], "timing after AGC");
        CHECK(shown.at[k][RX_CARRIER] > shown.at[k][RX_TIMING], "carrier after timing");
        CHECK(shown.at[k][RX_TRACKING] > shown.at[k][RX_CARRIER], "tracking after carrier");
        CHECK(best.bits[k] > 1000 && best.errs[k] == 0, "burst %d: %u/%u", k + 1, (unsigned)best.errs[k], (unsigned)best.bits[k]);
    }
    CHECK(shown.changes == 10, "five changes for each burst, none extra (%d)", shown.changes);
    TEST_DONE("test_bringup");
}
