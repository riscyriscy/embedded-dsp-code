/*
 * Embedded DSP Field Manual, Chapter 6: Loop Tuning and Bring-Up / Bring-up as a state machine
 * Listing 70 of 72 (index 69, added in December 2026; in book order it follows index 66), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_bringup.h | Checked by: tests/test_bringup.c: compiled into the state machine it runs
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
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
