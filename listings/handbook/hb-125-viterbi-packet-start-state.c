/*
 * Embedded DSP Handbook, Chapter 21: Forward Error Correction (FEC) / Packets: start state, tail bits and traceback depth
 * Listing 126 of 126 (index 125, added in December 2026; in book order it follows index 107), exactly as it appears in the book.
 * Status: tested | Built as: src/hb_fec.c include/hb_fec.h | Checked by: tests/test_D_fec.c: a packet starting from state 0 decodes its first bits under channel errors
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
#define VITERBI_START_PENALTY (1 << 28)

// Start of a packet: the encoder's shift register is zero.
void viterbi_init(viterbi_decoder_t *v) {
    memset(v, 0, sizeof *v);
    for (int state = 1; state < NUM_STATES; state++) {
        v->path_metric[state] = VITERBI_START_PENALTY;
    }
}
