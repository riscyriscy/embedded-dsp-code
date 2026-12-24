/* Soft QPSK LLRs, K=7 convolutional encoder, Viterbi decoder.
 * Source: Field Manual, Chapter 9. */
#ifndef FM_FEC_H
#define FM_FEC_H

#include "fm_qformat.h"

// LLR gain in Q15: 16384 = 0.5, so the LLR is half the Q15 axis value.
// Match it to your decoder's metric range; i * LLR_SCALE_Q must fit an int32_t.
#define LLR_SCALE_Q 16384

#define K 7

#define NUM_STATES (1 << (K - 1))

static inline int predecessor0(int state) { return state >> 1; }

static inline int predecessor1(int state) { return (state >> 1) | (1 << (K - 2)); }

#define VITERBI_DEPTH 35   // traceback depth, about 5 x K

// One winner bit per state per step packs into a uint64_t: 35 x 8 = 280 bytes of history.
typedef struct {
    int32_t  metric[NUM_STATES];
    uint64_t history[VITERBI_DEPTH];
    uint8_t  code[NUM_STATES];     // coded bits (out0 << 1 | out1) on the way in from predecessor0
    int      pos;
} viterbi_t;


/* ---- function prototypes / shared state ---- */
void qpsk_soft_llr(int32_t i, int32_t q, int32_t *llr_bit1, int32_t *llr_bit0);
void conv_encode_bit(uint8_t input_bit, uint8_t *out0, uint8_t *out1);
void viterbi_init(viterbi_t *v);
uint8_t viterbi_decode_step(viterbi_t *v, int32_t llr_out0, int32_t llr_out1);
void viterbi_flush(const viterbi_t *v, uint8_t *out);
void viterbi_acs_step(int32_t path_metric[NUM_STATES], int32_t branch_metrics[NUM_STATES][2], uint8_t winner_out[NUM_STATES]);
extern uint32_t shift_reg;

#endif /* FM_FEC_H */
