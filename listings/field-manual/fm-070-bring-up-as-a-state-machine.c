/*
 * Embedded DSP Field Manual, Chapter 6: Loop Tuning and Bring-Up / Bring-up as a state machine
 * Listing 71 of 72 (index 70, added in December 2026; in book order it follows index 69), exactly as it appears in the book.
 * Status: tested | Built as: src/fm_bringup.c | Checked by: tests/test_bringup.c: noise, burst, noise, burst; each stage entered in order, no bit errors while tracking
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Back to the start: hold the timing and carrier loops and forget what they had learned.
static void rx_bringup_restart(rx_bringup_t *b) {
    b->state = RX_NO_SIGNAL;
    b->unlocked = b->waiting = 0;
    b->trend = (gain_trend_t){ 0 };
    lock_detector_init(&b->agc_lock, 2048, 400, 256);
    lock_detector_init(&b->timing_lock, 2048, 600, 32);
    lock_detector_init(&b->carrier_lock, 2048, 2000, 32);
    b->rx->timing_loop = (timing_loop_t){ 0 };          // gains of 0 hold the loop
    b->rx->costas.freq = b->rx->costas.phase = 0;
    b->rx->nco.phase_inc = b->rx->nco.base_inc;
    b->rx->costas_enabled = false;
}

// Call after the receiver has its reset values: the timing gains are taken from it.
void rx_bringup_init(rx_bringup_t *b, qpsk_loopback_rx_t *rx) {
    b->rx = rx;
    b->timing_kp = rx->timing_loop.kp;
    b->timing_ki = rx->timing_loop.ki;
    b->gate = (signal_gate_t){ .open_level = 1 << 18, .close_level = 1 << 17, .hang = 1920 };
    b->seen_symbols = rx->symbols_processed;
    rx_bringup_restart(b);
}

// One ADC sample, already in Q15 (adc_to_q15(), Chapter 1). Each state waits for the
// lock detector of its own stage.
rx_state_t rx_bringup_sample(rx_bringup_t *b, int16_t raw, uint8_t tx_data_dibit) {
    qpsk_loopback_rx_t *rx = b->rx;
    if (!signal_gate_update(&b->gate, raw)) {
        if (b->state != RX_NO_SIGNAL) rx_bringup_restart(b);
        return b->state;                                // nothing to adapt to
    }
    if (b->state == RX_NO_SIGNAL) b->state = RX_AGC;

    rx->costas_enabled = (b->state >= RX_CARRIER);      // this machine decides, not a count
    qpsk_loopback_process_sample(rx, raw, tx_data_dibit);

    if (b->state == RX_AGC &&                           // tested once per sample
        lock_detector_update(&b->agc_lock, gain_trend_update(&b->trend, rx->agc.gain_q15))) {
        rx->timing_loop.kp = b->timing_kp;
        rx->timing_loop.ki = b->timing_ki;
        b->state = RX_TIMING;
    }
    if (rx->symbols_processed == b->seen_symbols) return b->state;
    b->seen_symbols = rx->symbols_processed;            // the rest once per symbol

    switch (b->state) {
    case RX_TIMING:
    case RX_CARRIER: {
        bool locked = (b->state == RX_TIMING)
            ? lock_detector_update(&b->timing_lock, rx->timing_error)
            : lock_detector_update(&b->carrier_lock, rx->phase_error);
        if (locked) {
            b->state = (b->state == RX_TIMING) ? RX_CARRIER : RX_TRACKING;
            b->waiting = 0;
        } else if (++b->waiting >= RX_STAGE_SYMBOLS) {
            rx_bringup_restart(b);                      // a false lock behind us: start over
            b->state = RX_AGC;
        }
        break;
    }
    case RX_TRACKING: {
        bool timing = lock_detector_update(&b->timing_lock, rx->timing_error);
        bool carrier = lock_detector_update(&b->carrier_lock, rx->phase_error);
        b->unlocked = (timing && carrier) ? 0 : b->unlocked + 1;
        if (b->unlocked >= RX_LOSS_SYMBOLS) {
            b->state = timing ? RX_CARRIER : RX_TIMING;
            b->unlocked = b->waiting = 0;
        }
        break;
    }
    default:
        break;
    }
    return b->state;
}
