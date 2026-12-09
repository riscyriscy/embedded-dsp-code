/* Source: Embedded DSP Handbook, Chapter 17 (LoRa / LoRaWAN: demodulating a LoRa symbol).
 * MIT License. Host build: includes hb_lora.h (LORA_SF, LORA_N, complex_t, cmul, fft). */
#include "hb_lora.h"

// One LoRa symbol is N = 2^SF complex samples at fs = BW, one sample per chip.
// Base up-chirp (symbol 0): phase(n) = pi * n^2 / N. The n^2 is reduced modulo 2N
// in integers first, so the float angle stays below 2*pi even at SF12.
void lora_make_upchirp(complex_t *chirp) {
    for (uint32_t n = 0; n < LORA_N; n++) {
        uint32_t m = (n * n) % (2u * LORA_N);
        float ph = 3.14159265f * (float)m / (float)LORA_N;
        chirp[n].re = cosf(ph);
        chirp[n].im = sinf(ph);
    }
}

// TX: symbol s is the base chirp cyclically shifted by s chips.
void lora_modulate_symbol(const complex_t *upchirp, int symbol, complex_t *out) {
    for (int n = 0; n < LORA_N; n++) out[n] = upchirp[(n + symbol) % LORA_N];
}

// RX: rx is one symbol window aligned to the symbol boundary; work holds N values.
// Multiplying by the conjugate chirp turns symbol s into a tone at bin s; the FFT finds it.
int lora_demod_symbol(const complex_t *rx, const complex_t *upchirp, complex_t *work) {
    for (int n = 0; n < LORA_N; n++) {
        complex_t down = { upchirp[n].re, -upchirp[n].im };   // the down-chirp
        work[n] = cmul(rx[n], down);
    }
    fft(work, work, LORA_N);                    // Chapter 7's fft(); in place is safe
    int best = 0;
    float best_p = -1.0f;
    for (int k = 0; k < LORA_N; k++) {
        float p = work[k].re * work[k].re + work[k].im * work[k].im;
        if (p > best_p) { best_p = p; best = k; }
    }
    return best;
}
