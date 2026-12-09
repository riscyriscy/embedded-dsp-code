/* Test signal for the Chapter 10 loopback at 4 samples/symbol: random data dibits, differential
 * encoding, Gray QPSK, a continuous-time root-raised-cosine pulse (alpha 0.35) evaluated at each
 * ADC instant, so a fractional delay and a sample-clock offset are exact, then a real passband at
 * carrier_hz + cfo_hz. */
#include <math.h>
#define FX_FS      38400.0
#define FX_BAUD    9600.0
#define FX_ALPHA   0.35
typedef struct { double amp, cfo_hz, phase0, carrier_hz, delay_sym, clock_ppm; uint32_t seed; } fixture_t;

static double fx_rrc(double t) {                 /* t in symbols, unit peak-energy shape */
    const double a = FX_ALPHA;
    if (fabs(t) < 1e-9) return 1.0 - a + 4.0 * a / M_PI;
    if (fabs(fabs(4.0 * a * t) - 1.0) < 1e-9)
        return a / sqrt(2.0) * ((1 + 2 / M_PI) * sin(M_PI / (4 * a)) + (1 - 2 / M_PI) * cos(M_PI / (4 * a)));
    return (sin(M_PI * t * (1 - a)) + 4 * a * t * cos(M_PI * t * (1 + a))) / (M_PI * t * (1 - pow(4 * a * t, 2)));
}

/* data[nsym] out, raw[nsamp] out. Amplitude scale: a lone symbol peaks near amp * 0.707 * 1.1. */
static void fx_make(const fixture_t *f, int nsym, int nsamp, uint8_t *data, int16_t *raw) {
    uint32_t s = f->seed ? f->seed : 987654321u;
    diff_qpsk_t enc = { 0 };
    static double si[1 << 16], sq[1 << 16];
    for (int k = 0; k < nsym; k++) {
        s = s * 1664525u + 1013904223u;
        data[k] = (uint8_t)((s >> 13) & 3);
        iq_sample_t c = qpsk_modulate_symbol(diff_qpsk_encode(&enc, data[k]));
        si[k] = c.i / 32768.0; sq[k] = c.q / 32768.0;
    }
    for (int n = 0; n < nsamp; n++) {
        double t = n * (1.0 + f->clock_ppm * 1e-6) / 4.0 - f->delay_sym;   /* symbols */
        double xi = 0, xq = 0;
        int k0 = (int)floor(t) - 6, k1 = (int)ceil(t) + 6;
        for (int k = k0; k <= k1; k++) if (k >= 0 && k < nsym) { double p = fx_rrc(t - k); xi += si[k] * p; xq += sq[k] * p; }
        double ph = 2.0 * M_PI * (f->carrier_hz + f->cfo_hz) * (t * 4.0) / FX_FS + f->phase0;
        double x = f->amp * 0.5 * (xi * cos(ph) - xq * sin(ph));
        raw[n] = (int16_t)lrint(x > 32767 ? 32767 : (x < -32768 ? -32768 : x));
    }
}
