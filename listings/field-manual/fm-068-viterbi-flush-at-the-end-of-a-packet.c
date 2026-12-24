/*
 * Embedded DSP Field Manual, Chapter 9: FEC and the CPU Budget / The Viterbi shape
 * Listing 69 of 69 (index 68, added in December 2026; in book order it follows index 67), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_fec.h src/fm_fec.c | Checked by: tests/test_fec.c: the last bits of a packet come out after the tail bits
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Writes the VITERBI_DEPTH bits viterbi_decode_step() still holds, oldest first; the last
// six are the tail. For a packet shorter than the window, its bits are the final entries.
void viterbi_flush(const viterbi_t *v, uint8_t *out) {
    int state = 0;                                         // where the tail bits end
    int t = (v->pos + VITERBI_DEPTH - 1) % VITERBI_DEPTH;  // newest column
    for (int n = VITERBI_DEPTH - 1; n >= 0; n--) {
        out[n] = (uint8_t)(state & 1);
        state = ((v->history[t] >> state) & 1) ? predecessor1(state) : predecessor0(state);
        t = t ? t - 1 : VITERBI_DEPTH - 1;
    }
}
