/* Signal-presence gate and AGC settling measure.
 * Source: Field Manual, Chapter 6. */
#ifndef FM_GATE_H
#define FM_GATE_H

#include "fm_qformat.h"

// With nothing on the input, the AGC winds its gain to the limit and the timing and carrier
// loops integrate noise. The gate looks at the raw input, ahead of the AGC, and says whether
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

/* ---- function prototypes / shared state ---- */
bool signal_gate_update(signal_gate_t *g, int16_t raw_sample);
int32_t gain_trend_update(gain_trend_t *t, int32_t gain_q15);

#endif /* FM_GATE_H */
