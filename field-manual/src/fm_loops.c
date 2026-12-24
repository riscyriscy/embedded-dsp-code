/* Loop-gain quantization macro and carrier-offset helpers.
 * Source: Field Manual, Chapter 6. */
#include "fm_loops.h"

// Worst-case offset from crystal tolerance, in Hz. rf_hz is the frequency the crystals set
// (915 MHz here), not an IF. ppm is the combined figure as a plain number (40.0f, not 40e-6f).
float carrier_offset_hz(float rf_hz, float ppm) {
    return rf_hz * ppm * 1e-6f;                    // 915 MHz, 40 ppm: 36.6 kHz
}

// Signed NCO step for a frequency trim, |offset_hz| < f_s / 2. A negative offset wraps correctly.
uint32_t nco_trim_for_offset(float offset_hz, float f_s) {
    return (uint32_t)(int32_t)((offset_hz / f_s) * 4294967296.0f);
}
