/*
 * Embedded DSP Handbook, Chapter 13: OFDM and Multicarrier Modulation / The core mechanism: IFFT at TX, FFT at RX
 * Listing 84 of 126 (index 83, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: src/hb_ofdm.c include/hb_ofdm.h (needs src/hb_qpsk.c, src/hb_fft.c) | Checked by: tests/test_D_ofdm.c: ifft vs naive IDFT, round trip N=2048, modulate vs IDFT of Gray QPSK, bit packing, TX->RX dibits
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Conceptual TX: map bits to per-subcarrier QPSK symbols, then IFFT to time domain.
// (Reuses complex_t and qpsk_modulate_symbol from Chapter 9.)

// A fixed-size, compile-time-bounded array, not a VLA: MISRA and several embedded
// toolchains (C89-only, some -std flags) reject `complex_t freq_domain[num_subcarriers]`
// when num_subcarriers is a runtime parameter rather than a constant. The bound also sets
// how big a caller-owned workspace below needs to be - see the not-on-the-stack note there.
#define OFDM_MAX_SUBCARRIERS 2048

// ifft(): the inverse transform, defined here in terms of the same forward fft() from
// Chapter 7 rather than a second, separately maintained butterfly implementation. The
// standard identity: conjugate the input, run the ordinary forward FFT unmodified,
// conjugate the result, and scale by 1/N. This reuses Chapter 7's fft() exactly as written.
//
// Conjugates freq_domain_in IN PLACE instead of copying it into a local scratch array
// first: freq_domain_in isn't read again by this caller after the call returns, and an
// extra OFDM_MAX_SUBCARRIERS-entry complex_t array is 2048 * 8 bytes = 16 KB, entirely
// the wrong place to put it, on the very stack frame a Cortex-M's default stack (often a
// handful of KB) least affords it. If a caller needs its frequency-domain array preserved
// past this call, that caller conjugates its own copy first; this function doesn't grow a
// hidden buffer to do that on every caller's behalf.
void ifft(complex_t *freq_domain_in, complex_t *time_domain_out, int n) {
    for (int i = 0; i < n; i++) {
        freq_domain_in[i].im = -freq_domain_in[i].im;
    }
    fft(freq_domain_in, time_domain_out, n);   // Chapter 7's forward FFT, called unmodified
    for (int i = 0; i < n; i++) {
        float re = time_domain_out[i].re;
        time_domain_out[i].re =  re / n;
        time_domain_out[i].im = -time_domain_out[i].im / n;
    }
}

// Subcarrier map. FFT bin k is frequency index k below n/2 and k - n from there up. The DC
// carrier and the band edges stay empty: DC collects the receiver's offset and LO leakage, and
// the edges give the analog filters room to roll off. Valid for power-of-two n from 64 up.
#define OFDM_USED(n)  ((n) * 13 / 32)   // carriers -used..-1 and 1..used (26 of them at n = 64)
#define PILOT_SPACING 4                 // divides 2 * used, so both band edges hold a pilot
#define PILOT_VALUE   23170.0f          // the known symbol every pilot carrier sends

typedef enum { SC_NULL, SC_PILOT, SC_DATA } sc_type_t;

sc_type_t ofdm_subcarrier_type(int k, int n) {
    int f = (k < n / 2) ? k : k - n;
    int used = OFDM_USED(n);
    if (f == 0 || f > used || f < -used) return SC_NULL;
    return ((f + used) % PILOT_SPACING == 0) ? SC_PILOT : SC_DATA;
}

// freq_domain_scratch is supplied by the caller, not a local array, so its
// OFDM_MAX_SUBCARRIERS * 8 bytes = 16 KB lives where the caller chooses (typically a
// static buffer declared once, as Chapter 4's Lab 0 does for its FFT buffers) instead of
// on this function's stack. Not reentrant: two contexts (two RTOS tasks, or an ISR and a
// task) that share one scratch buffer corrupt each other's symbol, so give each
// concurrent caller its own buffer.
void ofdm_modulate_symbol(uint8_t *bits, int num_subcarriers,
                            complex_t *freq_domain_scratch, complex_t *time_domain_out) {
    int d = 0;   // data carriers filled so far: 38 at num_subcarriers = 64, so 76 bits
    for (int k = 0; k < num_subcarriers; k++) {
        complex_t x = { 0.0f, 0.0f };                      // null carriers stay at zero
        sc_type_t type = ofdm_subcarrier_type(k, num_subcarriers);
        if (type == SC_PILOT) {
            x.re = PILOT_VALUE;
        } else if (type == SC_DATA) {
            // 4 dibits per byte, LSB first: data carrier d takes byte d/4, field d%4.
            uint8_t dibit = (bits[d / 4] >> ((d % 4) * 2)) & 0x3;
            iq_sample_t sym = qpsk_modulate_symbol(dibit);
            x.re = sym.i;
            x.im = sym.q;
            d++;
        }
        freq_domain_scratch[k] = x;
    }
    // IFFT: frequency bins -> time samples, including the 1/N scaling factor. Also
    // conjugates freq_domain_scratch in place (ifft()'s own note above); nothing here
    // reads it again afterward, so that's fine.
    ifft(freq_domain_scratch, time_domain_out, num_subcarriers);
}

// Typical caller: one static workspace, sized once at the compile-time ceiling, reused
// across every OFDM symbol rather than reallocated (let alone stack-allocated) per call.
static complex_t ofdm_tx_scratch[OFDM_MAX_SUBCARRIERS];

void example_ofdm_tx_call(uint8_t *bits, int num_subcarriers, complex_t *time_domain_out) {
    ofdm_modulate_symbol(bits, num_subcarriers, ofdm_tx_scratch, time_domain_out);
}
