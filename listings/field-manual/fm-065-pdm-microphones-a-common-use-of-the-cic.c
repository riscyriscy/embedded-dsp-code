/*
 * Embedded DSP Field Manual, Chapter 4: Multirate and CIC / PDM microphones: a common use of the CIC
 * Listing 66 of 69 (index 65, added in December 2026; in book order it follows index 20), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_cic.h src/fm_cic.c | Checked by: tests/test_filters.c: full scale, half scale, unity gain for Q15 input, left shift for small gains
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// The CIC output carries a gain of M^N (2^18 for order 3 at M = 64), so scale it before use.
// full_scale_log2 is the power of two that a full-scale input reaches at the output: 18 for
// PDM bits fed as +1 and -1, and 15 + 18 = 33 for a Q15 input.
int16_t cic_output_q15(int64_t v, int full_scale_log2) {
    int shift = full_scale_log2 - 15;
    int64_t y = shift >= 0 ? v >> shift : v * ((int64_t)1 << -shift);
    if (y > 32767) return 32767;     // +full scale is one count past INT16_MAX
    if (y < -32768) return -32768;
    return (int16_t)y;
}
