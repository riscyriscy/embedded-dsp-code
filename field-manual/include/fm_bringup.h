/* Receiver bring-up as a state machine.
 * Source: Field Manual, Chapter 6. */
#ifndef FM_BRINGUP_H
#define FM_BRINGUP_H

#include "fm_loopback.h"
#include "fm_gate.h"
#include "fm_lock.h"

typedef enum { RX_NO_SIGNAL, RX_AGC, RX_TIMING, RX_CARRIER, RX_TRACKING } rx_state_t;

#define RX_LOSS_SYMBOLS  128    // symbols in a row without lock before falling back
#define RX_STAGE_SYMBOLS 2000   // symbols a loop may take to lock before starting again

typedef struct {
    rx_state_t          state;
    qpsk_loopback_rx_t *rx;                     // the receiver this instance drives
    int32_t             timing_kp, timing_ki;   // saved; zero in the loop holds it
    signal_gate_t       gate;
    gain_trend_t        trend;
    lock_detector_t     agc_lock, timing_lock, carrier_lock;
    uint32_t            seen_symbols;
    int                 unlocked, waiting;      // symbols without lock: tracking, acquiring
} rx_bringup_t;

/* ---- function prototypes / shared state ---- */
void rx_bringup_init(rx_bringup_t *b, qpsk_loopback_rx_t *rx);
rx_state_t rx_bringup_sample(rx_bringup_t *b, int16_t raw, uint8_t tx_data_dibit);

#endif /* FM_BRINGUP_H */
