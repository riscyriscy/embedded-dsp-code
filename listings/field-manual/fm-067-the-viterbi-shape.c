/*
 * Embedded DSP Field Manual, Chapter 9: FEC and the CPU Budget / The Viterbi shape
 * Listing 68 of 72 (index 67, added in December 2026; in book order it follows index 46), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_fec.h src/fm_fec.c | Checked by: tests/test_fec.c: noisy-channel decoding, soft against hard decisions
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
#define VITERBI_DEPTH 35   // traceback depth, about 5 x K

// One winner bit per state per step packs into a uint64_t: 35 x 8 = 280 bytes of history.
typedef struct {
    int32_t  metric[NUM_STATES];
    uint64_t history[VITERBI_DEPTH];
    uint8_t  code[NUM_STATES];     // coded bits (out0 << 1 | out1) on the way in from predecessor0
    int      pos;
} viterbi_t;

void viterbi_init(viterbi_t *v) {
    memset(v, 0, sizeof *v);
    for (int s = 1; s < NUM_STATES; s++) v->metric[s] = 1 << 28;   // the encoder starts in state 0
    for (int s = 0; s < NUM_STATES; s++) {                         // s is also the 7-bit register
        v->code[s] = (uint8_t)((__builtin_parity(s & 0x4F) << 1) | __builtin_parity(s & 0x6D));
    }
}

// One trellis step. llr_out0 and llr_out1 are the LLRs of the two coded bits (positive means a
// 0 is more likely; with qpsk_soft_llr() they are llr_bit1 and llr_bit0). Returns the data bit
// that entered the encoder VITERBI_DEPTH steps ago: the first 35 results are not data.
uint8_t viterbi_decode_step(viterbi_t *v, int32_t llr_out0, int32_t llr_out1) {
    // Branch metrics: expecting a 1 costs +llr, expecting a 0 costs -llr, and lower is better.
    // Both generators tap the oldest bit, so predecessor1 sends the opposite pair of bits.
    const int32_t cost[4] = { -llr_out0 - llr_out1, -llr_out0 + llr_out1,
                               llr_out0 - llr_out1,  llr_out0 + llr_out1 };
    int32_t bm[NUM_STATES][2];
    for (int s = 0; s < NUM_STATES; s++) {
        bm[s][0] = cost[v->code[s]];
        bm[s][1] = -bm[s][0];
    }

    uint8_t winner[NUM_STATES];
    viterbi_acs_step(v->metric, bm, winner);

    uint64_t bits = 0;
    int best = 0;
    for (int s = NUM_STATES - 1; s >= 0; s--) {
        bits = (bits << 1) | winner[s];
        if (v->metric[s] < v->metric[best]) best = s;
    }
    int32_t least = v->metric[best];
    for (int s = 0; s < NUM_STATES; s++) v->metric[s] -= least;   // or they grow without bound

    // Traceback: walk the recorded winners back from the best state.
    v->history[v->pos] = bits;
    int state = best, t = v->pos;
    for (int n = 0; n < VITERBI_DEPTH; n++) {
        state = ((v->history[t] >> state) & 1) ? predecessor1(state) : predecessor0(state);
        t = t ? t - 1 : VITERBI_DEPTH - 1;
    }
    v->pos = (v->pos + 1) % VITERBI_DEPTH;
    return (uint8_t)(state & 1);
}
