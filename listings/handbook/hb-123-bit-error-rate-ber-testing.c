/*
 * Embedded DSP Handbook, Chapter 22: Test and Validation Methodology / Bit error rate (BER) testing
 * Listing 124 of 126 (index 123, added in December 2026; in book order it follows index 111), exactly as it appears in the book.
 * Status: tested | Built as: src/hb_testkit.c include/hb_testkit.h | Checked by: tests/test_D_testkit.c: a 14-bit lag through 3 errors, whole-symbol steps, no false alignment
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// The received bits lag the transmitted ones by the delay of every filter and equalizer in
// the chain. Find that lag on a stretch of known data before counting: rx[d + n] is compared
// with tx[n] for each candidate delay d. step is 1 for BPSK and 2 for QPSK (whole symbols).
// rx must hold window + max_delay bits. Returns -1 if even the best delay disagrees in more
// than a quarter of the bits: a wrong delay disagrees in about half.
int ber_find_delay(const uint8_t *tx, const uint8_t *rx, int window, int max_delay, int step) {
    int best_delay = -1, best_errors = window / 4 + 1;
    for (int d = 0; d <= max_delay; d += step) {
        int errors = 0;
        for (int n = 0; n < window; n++) errors += (tx[n] != rx[d + n]);
        if (errors < best_errors) { best_errors = errors; best_delay = d; }
    }
    return best_delay;
}
