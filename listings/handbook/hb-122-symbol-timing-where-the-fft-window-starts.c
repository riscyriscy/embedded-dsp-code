/*
 * Embedded DSP Handbook, Chapter 13: OFDM and Multicarrier Modulation / Symbol timing: where the FFT window starts
 * Listing 123 of 126 (index 122, added in December 2026; in book order it follows index 85), exactly as it appears in the book.
 * Status: tested | Built as: src/hb_ofdm.c include/hb_ofdm.h | Checked by: tests/test_D_ofdm.c: timing over 50 bursts within 3 samples late and 1 early, then CFO, comb pilots and equalizer decode every data carrier
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Symbol timing from the cyclic prefix. The prefix repeats n samples later, so the correlation
// between the two windows peaks where a symbol starts. The score is |P| - 0.9 * E/2, the
// maximum-likelihood form (van de Beek, Sandell and Borjesson, 1997) for a high SNR: unlike a
// correlation divided by energy, it does not favor a nearly empty window at the edge of a burst.
// rx must hold search_len + n + cp_len samples. Returns the index where the prefix starts.
int ofdm_symbol_timing(const complex_t *rx, int search_len, int n, int cp_len) {
    int best = 0;
    float best_score = -1e30f;
    for (int d = 0; d < search_len; d++) {
        complex_t p = cfo_estimate_from_cp(&rx[d], n, cp_len);
        float energy = 0.0f;
        for (int i = 0; i < cp_len; i++) {
            complex_t a = rx[d + i], b = rx[d + i + n];
            energy += a.re * a.re + a.im * a.im + b.re * b.re + b.im * b.im;
        }
        float score = sqrtf(p.re * p.re + p.im * p.im) - 0.45f * energy;
        if (score > best_score) { best_score = score; best = d; }
    }
    return best;
}
