/*
 * Embedded DSP Field Manual, Chapter 6: Loop Tuning and Bring-Up / Signal presence and AGC lock
 * Listing 67 of 72 (index 66, added in December 2026; in book order it follows index 39), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_gate.h src/fm_gate.c | Checked by: tests/test_gate.c: open and close levels, hang time, AGC lock declared near the settled gain
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// With nothing on the input, the AGC winds its gain to the limit and the timing and carrier
// loops integrate noise. The gate looks at the Q15 input, ahead of the AGC, and says whether
// there is anything to adapt to. It has two levels and a hang time, so a short fade neither
// closes nor chatters it.
typedef struct {
    int32_t  power;         // smoothed raw power, Q30
    int32_t  open_level;    // power that means a signal has arrived
    int32_t  close_level;   // lower: under this it may have gone
    uint16_t hang;          // samples under close_level before it counts as gone
    uint16_t quiet_count;
    bool     present;
} signal_gate_t;

// The AGC does not settle AT its target power (attack is faster than release, so it rests
// below it), so "power near target" is the wrong lock test. "The gain has stopped moving" is
// the right one: compare the gain with a slow average of itself.
typedef struct {
    int32_t slow_q8;        // slow average of the gain, 8 extra fraction bits; 0 = not started
} gain_trend_t;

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
