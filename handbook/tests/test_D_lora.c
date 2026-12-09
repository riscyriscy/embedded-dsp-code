/* Chapter 17, LoRa symbol demodulation (src/hb_lora.c, with fft() from src/hb_fft.c).
 *
 * Independent references (nothing below calls the code under test to compute an expectation):
 *   - the chirp written from the closed form exp(j pi n^2 / N) in double;
 *   - a naive O(N^2) DFT in double for the dechirped peak;
 *   - Gaussian noise from Box-Muller on the test's own LCG. */
#include <stdint.h>
#include <string.h>
#include "check.h"
#include "hb_lora.h"

#define PI_D 3.14159265358979323846

static double urand(void) { return ((double)(lcg_next() & 0xFFFFFF) + 0.5) / 16777216.0; }
static double gauss(void) { return sqrt(-2.0 * log(urand())) * cos(2.0 * PI_D * urand()); }

/* Symbol error rate over n_sym random symbols at a given SNR (dB, over the full bandwidth)
 * and carrier offset (in FFT bins). */
static double ser(const complex_t *up, double snr_db, double cfo_bins, int n_sym) {
    complex_t tx[LORA_N], rx[LORA_N], work[LORA_N];
    double sigma = sqrt(0.5 * pow(10.0, -snr_db / 10.0));
    int errors = 0;
    for (int i = 0; i < n_sym; i++) {
        int s = (int)(lcg_next() % LORA_N);
        lora_modulate_symbol(up, s, tx);
        for (int n = 0; n < LORA_N; n++) {
            double a = 2.0 * PI_D * cfo_bins * n / LORA_N, c = cos(a), d = sin(a);
            rx[n].re = (float)(tx[n].re * c - tx[n].im * d + sigma * gauss());
            rx[n].im = (float)(tx[n].re * d + tx[n].im * c + sigma * gauss());
        }
        if (lora_demod_symbol(rx, up, work) != s) errors++;
    }
    return (double)errors / n_sym;
}

int main(void) {
    complex_t up[LORA_N], tx[LORA_N], work[LORA_N];
    lora_make_upchirp(up);

    /* The chirp against the closed form. */
    double worst = 0;
    for (int n = 0; n < LORA_N; n++) {
        double ph = PI_D * (double)n * n / LORA_N;
        worst = fmax(worst, fabs(up[n].re - cos(ph)) + fabs(up[n].im - sin(ph)));
    }
    CHECK(worst < 1e-5, "chirp vs exp(j pi n^2/N): worst error %g", worst);

    /* Noiseless: every symbol value comes back, and the dechirped tone sits at bin s by a naive DFT. */
    int bad = 0, dft_bad = 0;
    for (int s = 0; s < LORA_N; s++) {
        lora_modulate_symbol(up, s, tx);
        if (lora_demod_symbol(tx, up, work) != s) bad++;
        int best = 0; double best_p = -1;
        for (int k = 0; k < LORA_N; k++) {
            double re = 0, im = 0;
            for (int n = 0; n < LORA_N; n++) {
                double pr = PI_D * ((double)((n + s) % LORA_N) * ((n + s) % LORA_N) - (double)n * n) / LORA_N
                            - 2.0 * PI_D * (double)k * n / LORA_N;
                re += cos(pr); im += sin(pr);
            }
            if (re * re + im * im > best_p) { best_p = re * re + im * im; best = k; }
        }
        if (best != s) dft_bad++;
    }
    CHECK(bad == 0, "noiseless: %d of %d symbols wrong", bad, LORA_N);
    CHECK(dft_bad == 0, "naive DFT of the dechirped symbol peaks at bin s: %d wrong", dft_bad);

    /* Below the noise floor: processing gain of 10*log10(128) = 21.1 dB. */
    double s_m5 = ser(up, -5.0, 0.0, 4000), s_m75 = ser(up, -7.5, 0.0, 4000), s_m10 = ser(up, -10.0, 0.0, 4000), s_m15 = ser(up, -15.0, 0.0, 2000);
    printf("  SF%d SER: %.4f at -5 dB, %.4f at -7.5 dB, %.4f at -10 dB, %.4f at -15 dB SNR\n", LORA_SF, s_m5, s_m75, s_m10, s_m15);
    CHECK(s_m5 == 0.0, "SER at -5 dB SNR = %g", s_m5);
    CHECK(s_m75 < 0.005, "SER at -7.5 dB SNR = %g", s_m75);
    CHECK(s_m10 < 0.1, "SER at -10 dB SNR = %g", s_m10);
    CHECK(s_m15 > 0.2, "SER at -15 dB SNR = %g (should have fallen apart)", s_m15);

    /* A carrier offset of a whole bin moves every symbol by one; half a bin splits the peak. */
    double s_c1 = ser(up, 20.0, 1.0, 500), s_c03 = ser(up, -5.0, 0.3, 2000), s_c05 = ser(up, -5.0, 0.5, 2000);
    printf("  carrier offset: 1 bin at 20 dB -> SER %.3f; at -5 dB, 0.3 bin -> %.4f, 0.5 bin -> %.4f\n", s_c1, s_c03, s_c05);
    CHECK(s_c1 == 1.0, "one-bin offset moves every symbol: SER %g", s_c1);
    CHECK(s_c05 > s_c03, "half-bin offset worse than 0.3 bin");

    TEST_DONE("test_D_lora");
}
