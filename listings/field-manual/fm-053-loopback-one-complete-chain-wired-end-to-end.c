/*
 * Embedded DSP Field Manual, Chapter 10: Testing the Chain / Loopback: one complete chain, wired end to end
 * Listing 54 of 64 (index 53, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: (init block, mirrored in tests/test_chain.c) | Checked by: tests/test_chain.c loopback_init()
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
qpsk_loopback_rx_t rx = { 0 };   // zero every field first - history[], y_i/y_q, ted state, and
                                   // the bool/uint32_t counters all start at a valid, silent zero.
rx.agc.gain_q15      = 32768;     // 1.0 - AGC ramps from unity, not from a guess
rx.agc.target_power  = 1 << 28;   // Q30: a quarter of full scale^2 (RMS 0.5)
rx.agc.attack_shift  = 4;         // faster: anti-clip
rx.agc.release_shift = 8;         // slower: anti-pumping
rx.nco.base_inc = rx.nco.phase_inc =
    nco_phase_inc_for_freq(carrier_hz, 38400.0f);  // carrier_hz: your chain's own IF/carrier;
                                                     // fs = 9600 baud x 4 sps = 38400 Hz here
// decim_i/decim_q take the halfband taps and rrc_i/rrc_q the RRC taps (Chapter 5),
// loaded below; history[] and idx are already zero from the { 0 } above.
rx.costas.kp = COSTAS_KP_Q16(0.05192, 16800.0);    // Chapter 6's worked example,
rx.costas.ki = COSTAS_KI_Q16(0.001385, 16800.0, 4); // Kd = 2 * 8400, NCO at 4 sps
rx.timing_loop.kp = FLOAT_TO_Q16(0.02631 / 0.040);  // Bn*T = 0.01, zeta = 0.707; Gardner
rx.timing_loop.ki = FLOAT_TO_Q16(0.000351 / 0.040); // Kd = 0.040 per Q15 step of mu
fir_init_q15(&rx.decim_i, decim_coeffs_q15);
fir_init_q15(&rx.decim_q, decim_coeffs_q15);
fir_init_q15(&rx.rrc_i, rrc_coeffs_q15);
fir_init_q15(&rx.rrc_q, rrc_coeffs_q15);
