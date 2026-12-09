/*
 * Embedded DSP Field Manual, Chapter 6: Loop Tuning and Bring-Up / Phase ambiguity: differential coding
 * Listing 64 of 64 (index 63, added in December 2026; in book order it follows index 39), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_diffq.h src/fm_diffq.c | Checked by: tests/test_diffq.c (printed vector, all four rotations, one error -> two data errors); tests/test_chain.c
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
typedef struct { uint8_t quadrant; } diff_qpsk_t;   // both ends start at quadrant 0

// Quadrant of each Gray dibit, counted counterclockwise from (+,+): 00 -> 0, 10 -> 1,
// 11 -> 2, 01 -> 3. A Costas loop locked a quarter turn away adds the same number to
// every quadrant, so the step from one symbol to the next does not change.
static const uint8_t dibit_to_quadrant[4] = { 0, 3, 1, 2 };
static const uint8_t quadrant_to_dibit[4] = { 0x0, 0x2, 0x3, 0x1 };

// TX: the data dibit picks a step of 0 to 3 quarter turns; send the new quadrant.
uint8_t diff_qpsk_encode(diff_qpsk_t *s, uint8_t data_dibit) {
    s->quadrant = (uint8_t)((s->quadrant + dibit_to_quadrant[data_dibit & 3]) & 3);
    return quadrant_to_dibit[s->quadrant];
}

// RX: the step between the last two decided quadrants is the data dibit.
uint8_t diff_qpsk_decode(diff_qpsk_t *s, uint8_t rx_dibit) {
    uint8_t q = dibit_to_quadrant[rx_dibit & 3];
    uint8_t step = (uint8_t)((q - s->quadrant) & 3);
    s->quadrant = q;
    return quadrant_to_dibit[step];
}
