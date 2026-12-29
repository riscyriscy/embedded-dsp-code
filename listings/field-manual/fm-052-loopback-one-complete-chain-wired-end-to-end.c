/*
 * Embedded DSP Field Manual, Chapter 10: Testing the Chain / Loopback: one complete chain, wired end to end
 * Listing 53 of 72 (index 52, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_loopback.h src/fm_loopback.c | Checked by: tests/test_chain.c (4 sps fixture: fractional timing offsets, -45 to +60 Hz, 200 ppm clock offset; 0 bit errors after acquisition over 2000 symbols; timing-loop-off control)
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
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
    int32_t        mu;                    // Q15: decision instant, a fraction of a 2-sps sample
                                          // past y[1]
    int            decim_phase;           // which of each pair of ADC samples is kept
    int            strobe_count;          // 2-sps samples since the last decision
    uint32_t       symbols_processed;
    bool           costas_enabled;
    int32_t        timing_error;          // latest detector outputs, for the lock
    int32_t        phase_error;           // detectors of Chapter 6
    diff_qpsk_t    diff;                  // differential decoder (Chapter 6)
    ber_counter_t  ber;
} qpsk_loopback_rx_t;

static uint8_t qpsk_loopback_process_symbol(qpsk_loopback_rx_t *rx, uint8_t tx_data_dibit) {
    // The decision sample sits mu past y[1]; the mid-symbol sample is one 2-sps sample earlier.
    int32_t i_curr = timing_interpolate_linear(rx->y_i[1], rx->y_i[2], rx->mu);
    int32_t q_curr = timing_interpolate_linear(rx->y_q[1], rx->y_q[2], rx->mu);
    int32_t i_mid  = timing_interpolate_linear(rx->y_i[0], rx->y_i[1], rx->mu);
    int32_t q_mid  = timing_interpolate_linear(rx->y_q[0], rx->y_q[1], rx->mu);

    // Gardner on I and Q, errors summed. A positive error means the decision is late.
    rx->timing_error = gardner_error(&rx->ted_i, i_mid, i_curr)
                       + gardner_error(&rx->ted_q, q_mid, q_curr);
    rx->mu -= timing_loop_update(&rx->timing_loop, rx->timing_error);
    // next decision 3 samples on
    if (rx->mu >= 32768)  { rx->mu -= 32768; rx->strobe_count = -1; }
    else if (rx->mu < 0)  { rx->mu += 32768; rx->strobe_count = 1; }    // next decision 1 sample on

    if (rx->costas_enabled) {
        rx->phase_error = costas_phase_error(i_curr, q_curr);
        costas_update(&rx->costas, rx->phase_error);
        costas_apply_correction(&rx->costas, &rx->nco);
    }

    uint8_t dibit = qpsk_demodulate_symbol(i_curr, q_curr);
    uint8_t data = diff_qpsk_decode(&rx->diff, dibit);   // same bits at any of the 4 lock points
    ber_test_bit(&rx->ber, (tx_data_dibit >> 1) & 1, (data >> 1) & 1);
    ber_test_bit(&rx->ber, tx_data_dibit & 1, data & 1);

    if (++rx->symbols_processed == GARDNER_ONLY_SYMBOLS) rx->costas_enabled = true;
    return data;
}

// One ADC sample, already in Q15 (adc_to_q15(), Chapter 1), at 4 samples/symbol
// (fs = 38.4 kHz, carrier at fs/4).
void qpsk_loopback_process_sample(qpsk_loopback_rx_t *rx, int32_t raw_sample,
                                  uint8_t tx_data_dibit) {
    // Apply the current gain first, then let the AGC measure what came out:
    // its feedback loop closes on the OUTPUT power (Q30, at most 1 << 30).
    int32_t agc_sample = agc_apply(raw_sample, rx->agc.gain_q15);
    int16_t out = agc_sample_to_q15(agc_sample);
    agc_update(&rx->agc, out * out);

    int32_t i_q30, q_q30;
    quadrature_mix(&rx->nco, out, &i_q30, &q_q30);   // Q15 x Q15 -> Q30
    int16_t i = mixer_to_q15(i_q30), q = mixer_to_q15(q_q30);        // rescale + saturate to Q15

    // Lowpass at 4 sps, then keep every second sample: 2 samples/symbol from here on.
    int16_t di = fir_process_q15(&rx->decim_i, i);
    int16_t dq = fir_process_q15(&rx->decim_q, q);
    rx->decim_phase ^= 1;
    if (rx->decim_phase) return;

    rx->y_i[0] = rx->y_i[1];  rx->y_i[1] = rx->y_i[2];
    rx->y_i[2] = fir_process_q15(&rx->rrc_i, di);
    rx->y_q[0] = rx->y_q[1];  rx->y_q[1] = rx->y_q[2];
    rx->y_q[2] = fir_process_q15(&rx->rrc_q, dq);

    if (++rx->strobe_count >= 2) {   // a decision every 2 samples, give or take a timing slip
        rx->strobe_count = 0;
        qpsk_loopback_process_symbol(rx, tx_data_dibit);
    }
}

// Same "not from the real-time path" rule as dump_iq_buffer_uart above: call this from the
// main loop once per symbol, not from inside process_sample/process_symbol themselves. Two
// columns, symbol index and the two convergence numbers described above - enough for a host
// script to plot both time-series without touching the hot path at all.
void dump_loop_state_uart(const qpsk_loopback_rx_t *rx) {
    printf("%lu,%ld,%ld\n", (unsigned long)rx->symbols_processed,
           (long)rx->mu, (long)rx->costas.freq);
}
