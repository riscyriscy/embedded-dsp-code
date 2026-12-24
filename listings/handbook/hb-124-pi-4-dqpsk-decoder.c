/*
 * Embedded DSP Handbook, Chapter 12: Loop-Filter Tuning for Costas and Gardner Loops / Differential PSK: sidestepping the ambiguity instead of detecting it
 * Listing 125 of 126 (index 124, added in December 2026; in book order it follows index 82), exactly as it appears in the book.
 * Status: tested | Built as: src/hb_dqpsk.c include/hb_dqpsk.h | Checked by: tests/test_hb_dqpsk.c: round trip of every dibit at several phase offsets
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// pi/4-DQPSK: the first bit is the sign of the phase step, the second is set when the step
// is larger than 90 degrees. State and wrap handling are those of dqpsk_decode_symbol().
uint8_t pi4_dqpsk_decode_symbol(dqpsk_decoder_t *d, int32_t curr_phase_q31) {
    int32_t diff = (int32_t)((uint32_t)curr_phase_q31 - (uint32_t)d->prev_phase_q31);
    d->prev_phase_q31 = curr_phase_q31;

    const int32_t QUARTER = 0x40000000;  // 90 degrees
    uint8_t negative = diff < 0;
    uint8_t wide = diff > QUARTER || diff < -QUARTER;
    return (uint8_t)((negative << 1) | wide);
}
