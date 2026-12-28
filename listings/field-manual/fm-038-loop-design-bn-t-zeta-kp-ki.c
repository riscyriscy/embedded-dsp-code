/*
 * Embedded DSP Field Manual, Chapter 6: Loop Tuning and Bring-Up / Loop design: Bn*T, zeta, Kp, Ki
 * Listing 39 of 72 (index 38, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_loops.h src/fm_loops.c | Checked by: tests/test_nco_qpsk.c
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Worst-case offset from crystal tolerance, in Hz. rf_hz is the frequency the crystals set
// (915 MHz here), not an IF. ppm is the combined figure as a plain number (40.0f, not 40e-6f).
float carrier_offset_hz(float rf_hz, float ppm) {
    return rf_hz * ppm * 1e-6f;                    // 915 MHz, 40 ppm: 36.6 kHz
}

// Signed NCO step for a frequency trim, |offset_hz| < f_s / 2. A negative offset wraps correctly.
uint32_t nco_trim_for_offset(float offset_hz, float f_s) {
    return (uint32_t)(int32_t)((offset_hz / f_s) * 4294967296.0f);
}

// Coarse correction, before Costas is enabled. residual_hz is what remains after the radio's
// synthesizer has been retuned, measured from the preamble. The trim goes into base_inc,
// because costas_apply_correction() rebuilds phase_inc from base_inc on every symbol.
nco.base_inc += nco_trim_for_offset(residual_hz, 38400.0f);
nco.phase_inc = nco.base_inc;
