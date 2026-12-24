/* Soft QPSK LLRs, K=7 convolutional encoder, Viterbi decoder.
 * Source: Field Manual, Chapter 9. */
#include <string.h>
#include "fm_fec.h"

// Bit order matches qpsk_demodulate_symbol (Chapter 5) exactly: I is bit1, Q is bit0. A decoder
// fed llr_bit1/llr_bit0 in the other order silently swaps every symbol's two bits.
// Sign: qpsk_table sends a 0 as a positive axis value, so a positive LLR means 0 is more likely.
void qpsk_soft_llr(int32_t i, int32_t q, int32_t *llr_bit1, int32_t *llr_bit0) {
    *llr_bit1 = (i * LLR_SCALE_Q) >> 15;   // confidence for the I-axis bit
    *llr_bit0 = (q * LLR_SCALE_Q) >> 15;   // confidence for the Q-axis bit
}

uint32_t shift_reg = 0;

// The newest bit enters at bit 0, so the masks are the usual 171/133 octal
// generators (leftmost tap = the current input) written bit-reversed:
// 1111001 -> 1001111 = 0x4F, and 1011011 -> 1101101 = 0x6D.
void conv_encode_bit(uint8_t input_bit, uint8_t *out0, uint8_t *out1) {
    shift_reg = ((shift_reg << 1) | (input_bit & 1)) & ((1u << K) - 1);
    *out0 = __builtin_parity(shift_reg & 0x4F);   // 0171 octal generator
    *out1 = __builtin_parity(shift_reg & 0x6D);   // 0133 octal generator
}

void viterbi_acs_step(int32_t path_metric[NUM_STATES], int32_t branch_metrics[NUM_STATES][2],
                       uint8_t winner_out[NUM_STATES]) {
    int32_t new_metric[NUM_STATES];
    for (int state = 0; state < NUM_STATES; state++) {
        int32_t metric0 = path_metric[predecessor0(state)] + branch_metrics[state][0];
        int32_t metric1 = path_metric[predecessor1(state)] + branch_metrics[state][1];
        winner_out[state] = (metric0 <= metric1) ? 0 : 1;
        new_metric[state] = winner_out[state] ? metric1 : metric0;
    }
    for (int state = 0; state < NUM_STATES; state++) path_metric[state] = new_metric[state];
}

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
