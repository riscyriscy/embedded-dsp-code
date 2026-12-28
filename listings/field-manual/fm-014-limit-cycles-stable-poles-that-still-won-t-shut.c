/*
 * Embedded DSP Field Manual, Chapter 2: Filters You Ship / Limit cycles: stable poles that still oscillate
 * Listing 15 of 72 (index 14, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_simple_filters.h | Checked by: tests/test_filters.c
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
int32_t q15_mul_round(int32_t a, int32_t b) {
    int64_t product = (int64_t)a * b;
    return (int32_t)((product + (1 << 14)) >> 15);
}

// Round toward zero: the result is never larger in magnitude than the true product, so a
// recursion with |a| < 1 and zero input decays all the way to 0.
int32_t q15_mul_toward_zero(int32_t a, int32_t b) {
    return (int32_t)(((int64_t)a * b) / 32768);       // C division truncates toward zero
}
