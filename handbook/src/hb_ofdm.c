/* Source: Embedded DSP Handbook, Chapter 13 (OFDM and Multicarrier Modulation): HB[83] IFFT/FFT mapping, HB[84] cyclic prefix,
 * HB[85] CFO estimate from the CP, HB[86]/[87] one-tap equalizer + comb pilots, HB[88] PAPR clipping, HB[89] windowing.
 * MIT License.
 * Host build:
 *   - HB[83] calls qpsk_modulate_symbol()/iq_sample_t from Chapter 9 (HB[55]); pulled in via hb_qpsk.h (link src/hb_qpsk.c).
 *   - HB[83] ofdm_tx_scratch is a file-static array used only by example_ofdm_tx_call(); it stays in the .c file.
 *   - stdint.h / math.h are included (the listings use uint8_t, cosf, sqrtf). */
#include "hb_ofdm.h"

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

// Add cyclic prefix: copy the last cp_len samples to the front of the block.
void add_cyclic_prefix(complex_t *ofdm_symbol, int n, int cp_len, complex_t *out_with_cp) {
    for (int i = 0; i < cp_len; i++) {
        out_with_cp[i] = ofdm_symbol[n - cp_len + i];   // copy the tail to the front
    }
    for (int i = 0; i < n; i++) {
        out_with_cp[cp_len + i] = ofdm_symbol[i];
    }
}

// RX: discard the CP, then FFT the remainder.
void remove_cp_and_demod(complex_t *rx_with_cp, int n, int cp_len, complex_t *freq_domain_out) {
    fft(&rx_with_cp[cp_len], freq_domain_out, n);   // fft(): forward FFT, same butterfly core as Ch. 7
}

// CFO estimate from the cyclic prefix's self-similarity: correlate the CP against the tail
// of the same OFDM symbol it was copied from, n samples later. The phase of that correlation
// is directly proportional to the carrier frequency offset over one OFDM symbol period.
complex_t cfo_estimate_from_cp(const complex_t *rx_with_cp, int n, int cp_len) {
    complex_t corr = { 0.0f, 0.0f };
    for (int i = 0; i < cp_len; i++) {
        complex_t a = rx_with_cp[i];                  // the CP itself
        complex_t b = rx_with_cp[n + i];               // the tail sample it was copied from
        complex_t b_conj = { b.re, -b.im };
        complex_t prod = cmul(a, b_conj);              // cmul from Chapter 7
        corr.re += prod.re;
        corr.im += prod.im;
    }
    // atan2 of this value (Chapter 9) is the CFO phase over n samples, already signed as a
    // correction: atan2(corr.im, corr.re) / n is the phase_per_sample for cfo_correct().
    return corr;
}

// Correct CFO by rotating every sample in the block by the estimated per-sample phase
// increment, the same NCO-driven rotation as Chapter 9's quadrature mixer, just derived
// from this measurement instead of a fixed known frequency.
void cfo_correct(complex_t *block, int n, float phase_per_sample) {
    float phase = 0.0f;
    for (int i = 0; i < n; i++) {
        float c = cosf(phase), s = sinf(phase);
        float re = block[i].re * c - block[i].im * s;
        float im = block[i].re * s + block[i].im * c;
        block[i].re = re;
        block[i].im = im;
        phase += phase_per_sample;
    }
}

// Symbol timing from the cyclic prefix. The prefix repeats n samples later, so the correlation
// between the two windows peaks where a symbol starts. The score is |P| - 0.9 * E/2, the
// maximum-likelihood form (van de Beek, Sandell and Borjesson, 1997) for a high SNR: unlike a
// correlation divided by energy, it does not favor a nearly empty window at the edge of a burst.
// rx must hold search_len + n + cp_len samples. Returns the index where the prefix starts.
int ofdm_symbol_timing(const complex_t *rx, int search_len, int n, int cp_len) {
    int best = 0;
    float best_score = -1e30f;
    for (int d = 0; d < search_len; d++) {
        complex_t p = cfo_estimate_from_cp(&rx[d], n, cp_len);
        float energy = 0.0f;
        for (int i = 0; i < cp_len; i++) {
            complex_t a = rx[d + i], b = rx[d + i + n];
            energy += a.re * a.re + a.im * a.im + b.re * b.re + b.im * b.im;
        }
        float score = sqrtf(p.re * p.re + p.im * p.im) - 0.45f * energy;
        if (score > best_score) { best_score = score; best = d; }
    }
    return best;
}

// One-tap equalizer per subcarrier: divide received symbol by estimated channel gain H_k.
// A carrier the channel has nulled has no usable estimate: it comes back as 0, which a soft
// decoder reads as "no information" (an erasure), instead of as infinity or amplified noise.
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

// Channel gain at one pilot: received value divided by the known transmitted value.
static complex_t pilot_gain(complex_t received, complex_t known) {
    float mag_sq = known.re * known.re + known.im * known.im;
    complex_t known_conj = { known.re, -known.im };
    complex_t h = cmul(received, known_conj);
    h.re /= mag_sq;
    h.im /= mag_sq;
    return h;
}

// Walk the pilots from the lowest used frequency to the highest and interpolate linearly
// between neighbors. Frequency index f lives in FFT bin (f + n) % n. The walk crosses the
// empty DC carrier between the pilots at -2 and +2. Bins outside -used..used are not written.
void estimate_channel_comb_pilots(const complex_t *received, const complex_t *known_pilots,
                                    complex_t *channel_estimate, int n) {
    int used = OFDM_USED(n);
    complex_t prev = { 0.0f, 0.0f };
    for (int f = -used; f <= used; f += PILOT_SPACING) {
        int k = (f + n) % n;
        complex_t cur = pilot_gain(received[k], known_pilots[k]);
        channel_estimate[k] = cur;
        for (int j = 1; f > -used && j < PILOT_SPACING; j++) {
            float frac = (float)j / PILOT_SPACING;
            int g = (f - PILOT_SPACING + j + n) % n;
            channel_estimate[g].re = prev.re + frac * (cur.re - prev.re);
            channel_estimate[g].im = prev.im + frac * (cur.im - prev.im);
        }
        prev = cur;
    }
}

// Hard-clip an OFDM time-domain symbol's magnitude to a fixed ceiling, the simplest PAPR
// reduction technique: cheap to compute, but trades peak reduction for both in-band distortion
// (EVM degradation on the clipped samples themselves) and out-of-band spectral regrowth
// (Chapter 22's spectral mask concern), neither of which this function alone accounts for.
void ofdm_clip_papr(complex_t *time_domain, int n, float clip_ceiling) {
    for (int i = 0; i < n; i++) {
        float mag = sqrtf(time_domain[i].re * time_domain[i].re
                         + time_domain[i].im * time_domain[i].im);
        if (mag > clip_ceiling) {
            float scale = clip_ceiling / mag;
            time_domain[i].re *= scale;
            time_domain[i].im *= scale;   // preserve phase, only reduce magnitude
        }
    }
}

// Raised-cosine edge taper for one OFDM symbol. sym holds cp_len + n + window_len
// samples: the cyclic prefix, the n samples the receiver's FFT takes, and room for a
// cyclic suffix. The suffix repeats the first window_len samples after the prefix. Only
// the head of the prefix (rising) and the suffix (falling) are tapered, so the n FFT
// samples are untouched. The transmitter adds each symbol's suffix onto the head of the
// next symbol's prefix, so the taper adds no samples on air. Needs window_len <= cp_len.
void ofdm_apply_window(complex_t *sym, int n, int cp_len, int window_len) {
    for (int i = 0; i < window_len; i++) {
        sym[cp_len + n + i] = sym[cp_len + i];                 // cyclic suffix
    }
    for (int i = 0; i < window_len; i++) {
        // Sampled at (i + 0.5) / window_len so that the falling edge of one symbol and
        // the rising edge of the next sum to exactly 1 where they overlap.
        float ramp = 0.5f * (1.0f - cosf(3.14159265f * (i + 0.5f) / window_len));
        sym[i].re *= ramp;                                     // rising edge
        sym[i].im *= ramp;
        int t = cp_len + n + window_len - 1 - i;               // falling edge
        sym[t].re *= ramp;
        sym[t].im *= ramp;
    }
}
