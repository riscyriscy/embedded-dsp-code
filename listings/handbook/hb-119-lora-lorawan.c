/*
 * Embedded DSP Handbook, Chapter 17: Wireless Protocol Landscape: Wi-Fi, Thread, Zigbee, Z-Wave, and Others / LoRa / LoRaWAN
 * Listing 120 of 122 (index 119, added in December 2026; in book order it follows index 99), exactly as it appears in the book.
 * Status: tested | Built as: include/hb_lora.h src/hb_lora.c | Checked by: tests/test_D_lora.c (chirp vs closed form, all 128 symbols vs a naive DFT, SER at -5/-7.5/-10/-15 dB, one-bin and half-bin carrier offsets)
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
#define LORA_SF 7                      // spreading factor: 7 to 12
#define LORA_N  (1 << LORA_SF)         // chips (and samples) per symbol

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
