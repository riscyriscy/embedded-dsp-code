/*
 * Embedded DSP Field Manual, Chapter 2: Filters You Ship / The Q2.14 biquad, and why Q15 coefficients do not work
 * Listing 65 of 69 (index 64, added in December 2026; in book order it follows index 12), exactly as it appears in the book.
 * Status: reference-only | Built as: examples/biquad_df1.c | Checked by: needs CMSIS-DSP; impulse response and DC gain compared with the CMSIS-DSP library on a host
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// The Butterworth low-pass of this chapter in CMSIS-DSP's Direct Form I. Coefficients are
// Q2.14 with postShift 1. CMSIS wants a zero after b0, and ADDS the feedback terms, so a1
// and a2 are the negatives of the values in biquad_q15_t: {b0, 0, b1, b2, -a1, -a2}.
static const q15_t lp_coeffs[6] = { 329, 0, 658, 329, 25576, -10508 };
static q15_t lp_state[4];                  // x[n-1], x[n-2], y[n-1], y[n-2] for one stage
static arm_biquad_casd_df1_inst_q15 lp;

void lowpass_init(void) {
    arm_biquad_cascade_df1_init_q15(&lp, 1, lp_coeffs, lp_state, 1);   // 1 stage, postShift 1
}

void lowpass_block(const q15_t *in, q15_t *out, uint32_t n) {
    arm_biquad_cascade_df1_q15(&lp, in, out, n);
}
