/* Differential QPSK coding on Gray dibits.
 * Source: Field Manual, Chapter 6. */
#ifndef FM_DIFFQ_H
#define FM_DIFFQ_H

#include "fm_qformat.h"

typedef struct { uint8_t quadrant; } diff_qpsk_t;   // both ends start at quadrant 0

/* ---- function prototypes / shared state ---- */
uint8_t diff_qpsk_encode(diff_qpsk_t *s, uint8_t data_dibit);
uint8_t diff_qpsk_decode(diff_qpsk_t *s, uint8_t rx_dibit);

#endif /* FM_DIFFQ_H */
