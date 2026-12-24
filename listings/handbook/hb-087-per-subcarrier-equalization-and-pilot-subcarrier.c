/*
 * Embedded DSP Handbook, Chapter 13: OFDM and Multicarrier Modulation / Per-subcarrier equalization and pilot subcarriers
 * Listing 88 of 126 (index 87, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: src/hb_ofdm.c include/hb_ofdm.h | Checked by: tests/test_D_ofdm.c: exact for linear channel, == linear interpolation of true pilot gains, tail subcarriers covered
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Channel gain at one pilot: received value divided by the known transmitted value.
static complex_t pilot_gain(complex_t received, complex_t known) {
    float mag_sq = known.re * known.re + known.im * known.im;
    complex_t known_conj = { known.re, -known.im };
    complex_t h = cmul(received, known_conj);
    h.re /= mag_sq;
    h.im /= mag_sq;
    return h;
}

// Walk the pilots from the lowest used frequency to the highest and interpolate linearly
// between neighbors. Frequency index f lives in FFT bin (f + n) % n. The walk crosses the
// empty DC carrier between the pilots at -2 and +2. Bins outside -used..used are not written.
void estimate_channel_comb_pilots(const complex_t *received, const complex_t *known_pilots,
                                    complex_t *channel_estimate, int n) {
    int used = OFDM_USED(n);
    complex_t prev = { 0.0f, 0.0f };
    for (int f = -used; f <= used; f += PILOT_SPACING) {
        int k = (f + n) % n;
        complex_t cur = pilot_gain(received[k], known_pilots[k]);
        channel_estimate[k] = cur;
        for (int j = 1; f > -used && j < PILOT_SPACING; j++) {
            float frac = (float)j / PILOT_SPACING;
            int g = (f - PILOT_SPACING + j + n) % n;
            channel_estimate[g].re = prev.re + frac * (cur.re - prev.re);
            channel_estimate[g].im = prev.im + frac * (cur.im - prev.im);
        }
        prev = cur;
    }
}
