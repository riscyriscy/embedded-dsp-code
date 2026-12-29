/* Signal-presence gate and AGC settling measure.
 * Source: Field Manual, Chapter 6. */
#include "fm_gate.h"

// Call once per input sample, in Q15 (adc_to_q15(), Chapter 1). While it returns false,
// hold the AGC gain and both loops.
bool signal_gate_update(signal_gate_t *g, int16_t raw_sample) {
    int32_t p = (int32_t)raw_sample * raw_sample;
    g->power += (p - g->power) >> 6;                    // about 64 samples
    if (!g->present) {
        if (g->power > g->open_level) { g->present = true; g->quiet_count = 0; }
    } else if (g->power < g->close_level) {
        if (++g->quiet_count >= g->hang) g->present = false;
    } else {
        g->quiet_count = 0;
    }
    return g->present;
}

// Returns how far the gain sits from its own slow average, as a Q15 fraction of the average.
// Feed the result to a lock_detector_t: that is the AGC's lock detector.
int32_t gain_trend_update(gain_trend_t *t, int32_t gain_q15) {
    if (t->slow_q8 == 0) t->slow_q8 = gain_q15 << 8;
    t->slow_q8 += gain_q15 - (t->slow_q8 >> 8);         // about 256 samples
    int32_t slow = t->slow_q8 >> 8;
    if (slow < 1) slow = 1;
    return (int32_t)(((int64_t)(gain_q15 - slow) * 32768) / slow);
}
