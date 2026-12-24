/*
 * Embedded DSP Handbook, Chapter 6: STM32 FMAC (Filter Math Accelerator) / The IIR case: what changes from the FIR config above
 * Listing 30 of 126 (index 29, counting from 0 in book order), exactly as it appears in the book.
 * Status: reference-only | Built as: reference/hb_fmac_hal_iir_delta.c | Checked by: STM32 HAL FMAC delta for IIR (struct field assignments only)
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Delta from the FIR sFmacConfig above, for a 3-pole-3-zero compensator:
sFmacConfig.Filter     = FMAC_FUNC_IIR_DIRECT_FORM_1;
sFmacConfig.pCoeffB    = iir_coeffs_b_q15;    // b0, b1, b2, b3
sFmacConfig.CoeffBSize = 4;
sFmacConfig.pCoeffA    = iir_coeffs_a_q15;    // a1, a2, a3, with the signs FMAC expects (it adds)
sFmacConfig.CoeffASize = 3;
sFmacConfig.P = 4;                            // number of B coefficients
sFmacConfig.Q = 3;                            // number of A coefficients
sFmacConfig.CoeffBufferSize  = 4 + 3;         // X2 holds both sets
sFmacConfig.InputBaseAddress = 4 + 3;         // so X1 starts after them
// X1 must hold at least P samples and Y at least Q outputs, plus headroom, without
// overlapping. R, Clip, preload and start work as in the FIR workflow above.
