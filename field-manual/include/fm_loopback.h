/* Complete digital-loopback QPSK receiver.
 * Source: Field Manual, Chapter 10. */
#ifndef FM_LOOPBACK_H
#define FM_LOOPBACK_H

#include "fm_qformat.h"
#include "fm_agc.h"
#include "fm_nco.h"
#include "fm_fir.h"
#include "fm_timing.h"
#include "fm_costas.h"
#include "fm_ber.h"
#include "fm_qpsk.h"
#include "fm_diffq.h"
#include <stdio.h>

#define GARDNER_ONLY_SYMBOLS 40   // let timing converge before the (narrower) carrier loop
                                   // comes online - adapting both loops from sample 1 fights itself

typedef struct {
    agc_t          agc;
    nco_t          nco;                   // runs at the ADC rate, 4 samples/symbol
    fir_q15_t      decim_i, decim_q;      // halfband lowpass ahead of the decimate-by-2 (Chapter 4)
    fir_q15_t      rrc_i, rrc_q;          // matched filter at 2 samples/symbol (Chapter 5)
    int32_t        y_i[3], y_q[3];        // last three matched-filter outputs, [2] newest
    gardner_ted_t  ted_i, ted_q;
    timing_loop_t  timing_loop;
    costas_loop_t  costas;
    int32_t        mu;                    // Q15: decision instant, a fraction of a 2-sps sample past y[1]
    int            decim_phase;           // which of each pair of ADC samples is kept
    int            strobe_count;          // 2-sps samples since the last decision
    uint32_t       symbols_processed;
    bool           costas_enabled;
    int32_t        timing_error;          // latest detector outputs, for the lock
    int32_t        phase_error;           // detectors of Chapter 6
    diff_qpsk_t    diff;                  // differential decoder (Chapter 6)
    ber_counter_t  ber;
} qpsk_loopback_rx_t;

/* ---- function prototypes / shared state ---- */
void qpsk_loopback_process_sample(qpsk_loopback_rx_t *rx, int32_t raw_sample, uint8_t tx_data_dibit);
void dump_loop_state_uart(const qpsk_loopback_rx_t *rx);

#endif /* FM_LOOPBACK_H */
