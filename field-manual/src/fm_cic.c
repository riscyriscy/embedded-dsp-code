/* CIC decimator (order 3) and PDM front end.
 * Source: Field Manual, Chapter 4. */
#include "fm_cic.h"

uint64_t cic_integrator_step(cic_integrator_t *s, uint64_t input) {
    s->accum += input;                   // pure accumulator, no multiply
    return s->accum;
}

uint64_t cic_comb_step(cic_comb_t *s, uint64_t input) {
    uint64_t output = input - s->delay_reg;   // simple difference, no multiply
    s->delay_reg = input;
    return output;
}

// Decimate-by-M, order-3 CIC: 3 integrators at input rate, decimate by M, 3 combs at output rate.
// decim_counter is bounded to [0, M) by this function itself, not left to grow forever: a plain
// incrementing int, checked with `% M`, is a real signed-overflow bug on a decimator that runs
// for the life of the device (overflowing a signed int is undefined behavior in C, not just a
// wraparound). Resetting it here instead means the counter never leaves a small, fixed range.
bool cic_decimate_stage(cic_integrator_t integ[3], cic_comb_t comb[3], int32_t input,
                          uint32_t *decim_counter, int M, int64_t *output) {
    uint64_t x = (uint64_t)(int64_t)input;   // sign-extend first, then do the wrap-safe math
    for (int i = 0; i < 3; i++) x = cic_integrator_step(&integ[i], x);
    if (++(*decim_counter) < (uint32_t)M) return false;    // not a kept sample yet this cycle
    *decim_counter = 0;                                      // bounded to [0, M) - never grows
    for (int i = 0; i < 3; i++) x = cic_comb_step(&comb[i], x);
    *output = (int64_t)x;            // the true result, read back as two's complement, at full
                                     // width: the gain is M^3 (2^18 at M = 64). The caller
                                     // shifts it down. Any integrator wrap has cancelled.
    return true;
}

bool cic_decimator_process(cic_decimator_t *d, int32_t input, int M, int64_t *output) {
    return cic_decimate_stage(d->integ, d->comb, input, &d->decim_counter, M, output);
}

// Reuses cic_integrator_t/cic_comb_t/cic_decimator_t above; feeds one +-1 pulse per PDM
// clock instead of a multi-bit ADC sample.
void pdm_cic_feed_bit(cic_decimator_t *d, uint8_t pdm_bit, int M, bool *sample_ready,
                       int64_t *pcm_out) {
    int32_t pulse = pdm_bit_to_pm1(pdm_bit);
    *sample_ready = cic_decimator_process(d, pulse, M, pcm_out);
}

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
