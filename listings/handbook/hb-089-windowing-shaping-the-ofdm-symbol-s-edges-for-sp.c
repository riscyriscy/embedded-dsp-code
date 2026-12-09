/*
 * Embedded DSP Handbook, Chapter 13: OFDM and Multicarrier Modulation / Windowing: shaping the OFDM symbol's edges for spectral containment
 * Listing 90 of 122 (index 89, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: src/hb_ofdm.c include/hb_ofdm.h | Checked by: tests/test_D_ofdm.c: cyclic suffix written, prefix head and suffix on 0.5(1-cos(pi (i+1/2)/W)), FFT samples untouched, overlapped edges sum to 1
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Raised-cosine edge taper for one OFDM symbol. sym holds cp_len + n + window_len
// samples: the cyclic prefix, the n samples the receiver's FFT takes, and room for a
// cyclic suffix. The suffix repeats the first window_len samples after the prefix. Only
// the head of the prefix (rising) and the suffix (falling) are tapered, so the n FFT
// samples are untouched. The transmitter adds each symbol's suffix onto the head of the
// next symbol's prefix, so the taper adds no samples on air. Needs window_len <= cp_len.
void ofdm_apply_window(complex_t *sym, int n, int cp_len, int window_len) {
    for (int i = 0; i < window_len; i++) {
        sym[cp_len + n + i] = sym[cp_len + i];                 // cyclic suffix
    }
    for (int i = 0; i < window_len; i++) {
        // Sampled at (i + 0.5) / window_len so that the falling edge of one symbol and
        // the rising edge of the next sum to exactly 1 where they overlap.
        float ramp = 0.5f * (1.0f - cosf(3.14159265f * (i + 0.5f) / window_len));
        sym[i].re *= ramp;                                     // rising edge
        sym[i].im *= ramp;
        int t = cp_len + n + window_len - 1 - i;               // falling edge
        sym[t].re *= ramp;
        sym[t].im *= ramp;
    }
}
