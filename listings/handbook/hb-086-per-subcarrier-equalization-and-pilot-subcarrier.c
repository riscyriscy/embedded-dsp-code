/*
 * Embedded DSP Handbook, Chapter 13: OFDM and Multicarrier Modulation / Per-subcarrier equalization and pilot subcarriers
 * Listing 87 of 126 (index 86, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: src/hb_ofdm.c include/hb_ofdm.h | Checked by: tests/test_D_ofdm.c: equalize_subcarrier vs double complex division, H=0 non-finite note
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// One-tap equalizer per subcarrier: divide received symbol by estimated channel gain H_k.
// A carrier the channel has nulled has no usable estimate: it comes back as 0, which a soft
// decoder reads as "no information" (an erasure), instead of as infinity or amplified noise.
#define H_MIN_SQ 1e-4f   // |H|^2 40 dB below a unity channel

complex_t equalize_subcarrier(complex_t received, complex_t channel_estimate_h) {
    float mag_sq = channel_estimate_h.re * channel_estimate_h.re
                 + channel_estimate_h.im * channel_estimate_h.im;
    complex_t result = { 0.0f, 0.0f };
    if (mag_sq < H_MIN_SQ) return result;
    complex_t h_conj = { channel_estimate_h.re, -channel_estimate_h.im };
    complex_t numerator = cmul(received, h_conj);     // cmul from Chapter 7
    result.re = numerator.re / mag_sq;
    result.im = numerator.im / mag_sq;
    return result;
}
