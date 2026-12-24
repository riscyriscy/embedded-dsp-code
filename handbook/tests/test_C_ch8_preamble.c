/* Chapter 11: sliding-correlator preamble detection (HB[68]).
 * Reference: a double-precision complex correlation written independently in the test.  The reference preamble is given in
 * transmission order: ref[0] meets the OLDEST of the last PREAMBLE_LEN samples, so the output peaks on the preamble's
 * last sample. */
#include <stdint.h>
#include <string.h>
#include "check.h"
#include "hb_preamble.h"

#define STREAM 300
#define START  100                      /* preamble occupies samples START .. START+PREAMBLE_LEN-1 */
#define END    (START + PREAMBLE_LEN - 1)

static int16_t ri[PREAMBLE_LEN], rq[PREAMBLE_LEN];
static int64_t ref_energy;

/* preamble at the given amplitude and carrier phase, turning 'turns' revolutions over its length, in uniform noise */
static void make_stream(int16_t *xi, int16_t *xq, double amp, double phase, double turns, int noise) {
    for (int n = 0; n < STREAM; n++) {
        xi[n] = noise ? (int16_t)((int)(lcg_next() % (2 * noise + 1)) - noise) : 0;
        xq[n] = noise ? (int16_t)((int)(lcg_next() % (2 * noise + 1)) - noise) : 0;
    }
    for (int i = 0; i < PREAMBLE_LEN; i++) {
        double a = phase + 6.283185307179586 * turns * i / PREAMBLE_LEN;
        double si = ri[i] > 0 ? 1 : -1, sq = rq[i] > 0 ? 1 : -1;
        xi[START + i] += (int16_t)lrint(amp * (si * cos(a) - sq * sin(a)) / sqrt(2.0));
        xq[START + i] += (int16_t)lrint(amp * (si * sin(a) + sq * cos(a)) / sqrt(2.0));
    }
}

static void run(const int16_t *xi, const int16_t *xq, float *at_end, float *best_other, int *best_n) {
    preamble_corr_t c; memset(&c, 0, sizeof c); float best = -1.0f; *best_other = 0.0f; *best_n = -1;
    for (int n = 0; n < STREAM; n++) {
        float y = preamble_correlate(&c, ri, rq, ref_energy, xi[n], xq[n]);
        if (n == END) *at_end = y; else if (n >= PREAMBLE_LEN - 1 && y > *best_other) *best_other = y;
        if (y > best) { best = y; *best_n = n; }
    }
}

int main(void) {
    lcg_state = 4242u;
    for (int i = 0; i < PREAMBLE_LEN; i++) {
        ri[i] = ((lcg_next() >> 3) & 1) ? 1000 : -1000;
        rq[i] = ((lcg_next() >> 3) & 1) ? 1000 : -1000;
        ref_energy += (int64_t)ri[i] * ri[i] + (int64_t)rq[i] * rq[i];
    }
    static int16_t xi[STREAM], xq[STREAM];
    float at_end, other; int best_n;

    /* 1. matches the double-precision definition at every sample */
    make_stream(xi, xq, 1500.0, 0.4, 0.0, 200);
    preamble_corr_t c; memset(&c, 0, sizeof c); int bad = 0;
    for (int n = 0; n < STREAM; n++) {
        float y = preamble_correlate(&c, ri, rq, ref_energy, xi[n], xq[n]);
        double re = 0, im = 0, e = 0;
        for (int i = 0; i < PREAMBLE_LEN; i++) {
            int k = n - PREAMBLE_LEN + 1 + i; if (k < 0) continue;
            re += (double)xi[k] * ri[i] + (double)xq[k] * rq[i];
            im += (double)xq[k] * ri[i] - (double)xi[k] * rq[i];
            e += (double)xi[k] * xi[k] + (double)xq[k] * xq[k];
        }
        double want = e > 0 ? (re * re + im * im) / (e * (double)ref_energy) : 0;
        if (fabs(y - want) > 1e-5) bad++;
    }
    CHECK(bad == 0, "correlator deviates from the definition at %d samples", bad);

    /* 2. any carrier phase and any level: peak near 1 at the preamble end, well clear of everything else */
    const double amps[] = { 60.0, 1500.0, 29000.0 };
    for (int a = 0; a < 3; a++) for (int p = 0; p < 8; p++) {
        make_stream(xi, xq, amps[a], p * 0.785398163, 0.0, (int)(amps[a] / 10));
        run(xi, xq, &at_end, &other, &best_n);
        CHECK(best_n == END && at_end > 0.9f && other < 0.5f, "amp %g phase %d/8: peak %.3f at %d, next %.3f", amps[a], p, at_end, best_n, other);
    }

    /* 3. a quarter turn of carrier rotation across the window leaves about 0.8 */
    make_stream(xi, xq, 8000.0, 1.0, 0.25, 0);
    run(xi, xq, &at_end, &other, &best_n);
    CHECK(at_end > 0.78f && at_end < 0.84f, "quarter-turn offset: %.3f, text says about 0.8", at_end);

    /* 4. silence returns 0, not a division by zero */
    memset(&c, 0, sizeof c);
    CHECK(preamble_correlate(&c, ri, rq, ref_energy, 0, 0) == 0.0f, "empty window");
    TEST_DONE("test_C_ch8_preamble");
}
