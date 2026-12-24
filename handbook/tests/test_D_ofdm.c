/* Chapter 13 (OFDM), HB[83]..HB[89] (src/hb_ofdm.c, with fft() from src/hb_fft.c and the QPSK table from src/hb_qpsk.c).
 *
 * Independent references used here (nothing below calls the code under test to compute an expectation):
 *   - a naive O(N^2) DFT/IDFT in long double, written from the definition;
 *   - a linear convolution of the time-domain TX stream with a short multipath impulse response (double), and the
 *     closed-form channel response H[k] = sum_l h[l] e^{-j 2 pi k l / N};
 *   - closed forms: an all-in-phase subcarrier set gives PAPR = N exactly; a CP-correlation phase of -2 pi eps; the
 *     raised-cosine ramp 0.5 (1 - cos(pi i / W)). */
#include <stdint.h>
#include <string.h>
#include <complex.h>
#include "check.h"
#include "hb_ofdm.h"

#define NMAX 2048
#define PI_D 3.14159265358979323846

static double frand(void) { return ((int)(lcg_next() & 0xFFFF) - 32768) / 32768.0; }   /* [-1, 1) */

/* sign = -1: forward DFT; sign = +1: inverse DFT (with 1/N). */
static void naive_dft(const double complex *x, double complex *X, int n, int sign) {
    for (int k = 0; k < n; k++) {
        long double re = 0, im = 0;
        for (int m = 0; m < n; m++) {
            long double ang = (long double)sign * 2.0L * 3.14159265358979323846L * (long double)((long long)k * m % n) / n;
            re += creal(x[m]) * cosl(ang) - cimag(x[m]) * sinl(ang);
            im += creal(x[m]) * sinl(ang) + cimag(x[m]) * cosl(ang);
        }
        X[k] = (double)re + I * (double)im;
        if (sign > 0) X[k] /= n;
    }
}

static complex_t cf(double complex z) { complex_t r = { (float)creal(z), (float)cimag(z) }; return r; }
static double complex cd(complex_t z) { return (double)z.re + I * (double)z.im; }

static double papr_db(const complex_t *x, int n) {
    double pk = 0, sum = 0;
    for (int i = 0; i < n; i++) { double p = (double)x[i].re * x[i].re + (double)x[i].im * x[i].im; if (p > pk) pk = p; sum += p; }
    return 10.0 * log10(pk / (sum / n));
}

static complex_t xs[NMAX], ys[NMAX], zs[NMAX], scratch[NMAX];
static double complex Xd[NMAX], Rd[NMAX];

/* reference QPSK point for a dibit, from the chapter's own description: bit1 = I sign (1 -> negative), bit0 = Q sign */
static double complex qpsk_ref(int dibit) {
    double a = 23170.0;
    return ((dibit & 2) ? -a : a) + I * ((dibit & 1) ? -a : a);
}

int main(void) {
    /* ===================== HB[83] ifft(): conjugate - fft - conjugate - /N ===================== */
    for (int trial = 0; trial < 3; trial++) {
        int n = (trial == 0) ? 8 : (trial == 1) ? 64 : 256;
        for (int k = 0; k < n; k++) { xs[k].re = (float)frand(); xs[k].im = (float)frand(); Xd[k] = cd(xs[k]); }
        naive_dft(Xd, Rd, n, +1);                       /* IDFT reference */
        ifft(xs, ys, n);
        double e = 0, pk = 0;
        for (int k = 0; k < n; k++) { double d = cabs(cd(ys[k]) - Rd[k]); if (d > e) e = d; if (cabs(Rd[k]) > pk) pk = cabs(Rd[k]); }
        CHECK(e < 1e-5 * (pk > 0 ? pk : 1) + 1e-7, "ifft n=%d vs naive IDFT: max abs error %g (peak %g)", n, e, pk);
        /* documented side effect: the input buffer is conjugated in place */
        int ok = 1;
        for (int k = 0; k < n; k++) if (xs[k].re != (float)creal(Xd[k]) || xs[k].im != -(float)cimag(Xd[k])) ok = 0;
        CHECK(ok, "ifft n=%d must leave its input conjugated in place (as the listing's comment says)", n);
    }
    /* round trip fft(ifft(X)) = X up to the maximum size the listing sizes its workspace for */
    {
        int n = OFDM_MAX_SUBCARRIERS;
        for (int k = 0; k < n; k++) { xs[k].re = (float)frand(); xs[k].im = (float)frand(); zs[k] = xs[k]; }
        ifft(xs, ys, n);
        fft(ys, scratch, n);
        double e = 0; for (int k = 0; k < n; k++) { double d = hypot(scratch[k].re - zs[k].re, scratch[k].im - zs[k].im); if (d > e) e = d; }
        CHECK(e < 5e-5, "fft(ifft(X)) round trip at N = OFDM_MAX_SUBCARRIERS = %d: max error %g", n, e);
    }

    /* ===================== HB[83] ofdm_modulate_symbol(): bit packing, QPSK mapping, 1/N scaling ===================== */
    {
        int n = 64; uint8_t bits[16];
        for (int b = 0; b < 16; b++) bits[b] = (uint8_t)(lcg_next() >> 3);
        /* independent description of the map and the packing: bins 0 and 27..37 empty, a pilot where the signed frequency
         * plus 26 is a multiple of 4, data elsewhere; data carrier d takes stream bits 2d and 2d+1, LSB first. */
        int d = 0, npil = 0, nnull = 0;
        for (int k = 0; k < n; k++) {
            int f = k < 32 ? k : k - 64;
            if (f == 0 || f > 26 || f < -26) { Xd[k] = 0; nnull++; }
            else if ((f + 26) % 4 == 0)      { Xd[k] = 23170.0; npil++; }
            else {
                int b0 = (bits[(2 * d) / 8] >> ((2 * d) % 8)) & 1, b1 = (bits[(2 * d + 1) / 8] >> ((2 * d + 1) % 8)) & 1;
                Xd[k] = qpsk_ref(b0 | (b1 << 1)); d++;
            }
        }
        CHECK(d == 38 && npil == 14 && nnull == 12, "n = 64: 38 data, 14 pilot, 12 null carriers (got %d, %d, %d)", d, npil, nnull);
        naive_dft(Xd, Rd, n, +1);
        ofdm_modulate_symbol(bits, n, scratch, ys);
        double e = 0; for (int k = 0; k < n; k++) { double d = cabs(cd(ys[k]) - Rd[k]); if (d > e) e = d; }
        CHECK(e < 0.05, "ofdm_modulate_symbol vs naive IDFT of the Gray-coded QPSK subcarriers: max error %g (amplitude ~ 23170/N)", e);
        /* and recover the subcarriers with the receive FFT: sign decisions must return the original dibits */
        fft(ys, zs, n);
        int wrong = 0;
        for (int k = 0; k < n; k++) {
            if (ofdm_subcarrier_type(k, n) != SC_DATA) continue;
            int dibit = ((creal(Xd[k]) < 0) ? 2 : 0) | ((cimag(Xd[k]) < 0) ? 1 : 0);
            int got = ((zs[k].re < 0) ? 2 : 0) | ((zs[k].im < 0) ? 1 : 0);
            if (got != dibit) wrong++;
        }
        CHECK(wrong == 0, "TX -> RX FFT recovers all %d subcarrier dibits (%d wrong)", n, wrong);
        /* example_ofdm_tx_call is a one-line wrapper around the same thing with a static workspace */
        ofdm_modulate_symbol(bits, n, scratch, ys);
        example_ofdm_tx_call(bits, n, zs);
        CHECK(memcmp(ys, zs, n * sizeof(complex_t)) == 0, "example_ofdm_tx_call == ofdm_modulate_symbol");
    }

    /* ===================== HB[84] cyclic prefix ===================== */
    {
        int n = 64, cp = 16; uint8_t bits[16];
        for (int b = 0; b < 16; b++) bits[b] = (uint8_t)(lcg_next() >> 4);
        ofdm_modulate_symbol(bits, n, scratch, ys);
        add_cyclic_prefix(ys, n, cp, zs);
        int ok = 1;
        for (int i = 0; i < cp; i++) if (zs[i].re != ys[n - cp + i].re || zs[i].im != ys[n - cp + i].im) ok = 0;
        for (int i = 0; i < n; i++) if (zs[cp + i].re != ys[i].re || zs[cp + i].im != ys[i].im) ok = 0;
        CHECK(ok, "CP = last cp_len samples copied in front, then the whole symbol");
        /* remove_cp_and_demod: after dropping the CP, the FFT must equal the FFT of the symbol (naive DFT reference) */
        remove_cp_and_demod(zs, n, cp, xs);
        for (int k = 0; k < n; k++) Xd[k] = cd(ys[k]);
        naive_dft(Xd, Rd, n, -1);
        double e = 0, pk = 0; for (int k = 0; k < n; k++) { double d = cabs(cd(xs[k]) - Rd[k]); if (d > e) e = d; if (cabs(Rd[k]) > pk) pk = cabs(Rd[k]); }
        CHECK(e < 1e-4 * pk, "remove_cp_and_demod == DFT of the payload part: max error %g (peak %g)", e, pk);
    }

    /* ===================== HB[84]+[79]: CP turns a multipath channel into one complex gain per subcarrier ===================== */
    {
        int n = 64, cp = 16, L = 4;
        double complex h[4] = { 1.0, 0.5 * cexp(I * PI_D / 3), 0.3 * cexp(-I * PI_D / 5), 0.2 };
        double complex Hk[64];
        for (int k = 0; k < n; k++) { Hk[k] = 0; for (int l = 0; l < L; l++) Hk[k] += h[l] * cexp(-I * 2 * PI_D * k * l / n); }
        for (int pass = 0; pass < 2; pass++) {
            int cpl = pass == 0 ? cp : 0;                          /* pass 1 is the negative control: no cyclic prefix */
            /* two consecutive symbols with their CPs; analyse the second one (the first one's tail leaks into it) */
            uint8_t b1[16], b2[16];
            for (int b = 0; b < 16; b++) { b1[b] = (uint8_t)(lcg_next() >> 2); b2[b] = (uint8_t)(lcg_next() >> 5); }
            static complex_t s1[NMAX], s2[NMAX], c1[NMAX], c2[NMAX];
            ofdm_modulate_symbol(b1, n, scratch, s1);
            ofdm_modulate_symbol(b2, n, scratch, s2);
            add_cyclic_prefix(s1, n, cpl, c1);
            add_cyclic_prefix(s2, n, cpl, c2);
            int len1 = n + cpl, total = 2 * (n + cpl);
            static double complex tx[2 * NMAX], rx[2 * NMAX];
            for (int i = 0; i < len1; i++) { tx[i] = cd(c1[i]); tx[len1 + i] = cd(c2[i]); }
            for (int i = 0; i < total; i++) { rx[i] = 0; for (int l = 0; l < L; l++) if (i - l >= 0) rx[i] += h[l] * tx[i - l]; }
            for (int i = 0; i < len1; i++) zs[i] = cf(rx[len1 + i]);        /* received second symbol incl. its CP slot */
            remove_cp_and_demod(zs, n, cpl, xs);                             /* Y[k] */
            /* transmitted subcarriers of symbol 2 (independent reference: DFT of the time samples that were sent) */
            for (int k = 0; k < n; k++) Xd[k] = cd(s2[k]);
            naive_dft(Xd, Rd, n, -1);                                        /* X[k] */
            double e_gain = 0, e_eq = 0, pkX = 0;
            for (int k = 0; k < n; k++) {
                double d = cabs(cd(xs[k]) - Hk[k] * Rd[k]); if (d > e_gain) e_gain = d;
                complex_t q = equalize_subcarrier(xs[k], cf(Hk[k]));
                double d2 = cabs(cd(q) - Rd[k]); if (d2 > e_eq) e_eq = d2;
                if (cabs(Rd[k]) > pkX) pkX = cabs(Rd[k]);
            }
            if (pass == 0) {
                CHECK(e_gain < 2e-4 * pkX, "with CP: Y[k] == H[k] X[k] for every subcarrier (max err %g, |X| ~ %g)", e_gain, pkX);
                CHECK(e_eq < 2e-4 * pkX, "with CP: one-tap equalizer recovers X[k] (max err %g)", e_eq);
                int wrong = 0;
                for (int k = 0; k < n; k++) {
                    /* the equalized point's quadrant must match the transmitted one */
                    if (ofdm_subcarrier_type(k, n) != SC_DATA) continue;
                    complex_t q = equalize_subcarrier(xs[k], cf(Hk[k]));
                    int tx_d = ((creal(Rd[k]) < 0) ? 2 : 0) | ((cimag(Rd[k]) < 0) ? 1 : 0);
                    int rx_d = ((q.re < 0) ? 2 : 0) | ((q.im < 0) ? 1 : 0);
                    if (tx_d != rx_d) wrong++;
                }
                CHECK(wrong == 0, "with CP: every QPSK data carrier of %d bins decoded correctly through a 4-tap multipath channel (%d wrong)", n, wrong);
            } else {
                CHECK(e_eq > 0.05 * pkX, "negative control: WITHOUT a CP the same equalizer must NOT recover X (max err %g vs |X| %g)", e_eq, pkX);
            }
        }
    }

    /* ===================== HB[86] equalize_subcarrier against complex division in double ===================== */
    {
        double worst = 0;
        for (int t = 0; t < 2000; t++) {
            double complex r = frand() * 3 + I * frand() * 3, hh = (frand() + 1.1) * cexp(I * PI_D * frand());
            if (cabs(hh) < 0.05) continue;
            complex_t q = equalize_subcarrier(cf(r), cf(hh));
            double complex ref = r / hh;
            double d = cabs(cd(q) - ref) / (cabs(ref) + 1e-9); if (d > worst) worst = d;
        }
        CHECK(worst < 1e-5, "equalize_subcarrier == received / H (relative error %g)", worst);
        complex_t zero = { 0.0f, 0.0f }, one = { 1.0f, 0.0f };
        complex_t q = equalize_subcarrier(one, zero);
        CHECK(q.re == 0.0f && q.im == 0.0f, "H = 0 (deep null) returns 0, an erasure (got %g,%g)", q.re, q.im);
        complex_t weak = { 0.02f, 0.0f };
        q = equalize_subcarrier(one, weak);
        CHECK_NEAR(q.re, 50.0, 1e-3, "|H| = 0.02 is above the floor and still divides");
    }

    /* ===================== HB[87] comb-pilot channel estimate over the carrier map ===================== */
    {
        int n = 64, used = 26; static complex_t rxs[NMAX], pil[NMAX], est[NMAX];
        double complex a0 = 0.8 + 0.3 * I, slope = (0.004 - 0.002 * I);
        double complex H[NMAX];
        for (int k = 0; k < n; k++) {
            int f = k < 32 ? k : k - 64;
            H[k] = a0 + slope * f;                                    /* channel exactly linear in frequency */
            pil[k] = cf(1.0);
            rxs[k] = cf(H[k] * (ofdm_subcarrier_type(k, n) == SC_PILOT ? 1.0 : qpsk_ref((k * 7 + 1) & 3) / 23170.0));
            est[k].re = 9999.0f; est[k].im = 9999.0f;                 /* sentinel */
        }
        estimate_channel_comb_pilots(rxs, pil, est, n);
        double e = 0; int untouched = 1;
        for (int k = 0; k < n; k++) {
            int f = k < 32 ? k : k - 64;
            if (f >= -used && f <= used) { double d = cabs(cd(est[k]) - H[k]); if (d > e) e = d; }
            else if (est[k].re != 9999.0f) untouched = 0;
        }
        CHECK(e < 1e-5, "pilots and interpolation are exact for a linear channel, DC included (max err %g)", e);
        CHECK(untouched, "bins outside -26..26 are not written");
        /* a frequency-selective channel: the estimate is the linear interpolation of the true pilot gains */
        double complex h2[4] = { 1.0, 0.5 * cexp(I * PI_D / 3), 0.3 * cexp(-I * PI_D / 5), 0.2 };
        for (int k = 0; k < n; k++) { H[k] = 0; for (int l = 0; l < 4; l++) H[k] += h2[l] * cexp(-I * 2 * PI_D * k * l / n); rxs[k] = cf(H[k]); }
        estimate_channel_comb_pilots(rxs, pil, est, n);
        double e2 = 0, e_vs_truth = 0;
        for (int f = -used; f <= used; f++) {
            int f0 = -used + ((f + used) / 4) * 4, f1 = f0 + 4 > used ? used : f0 + 4;
            double fr = (double)(f - f0) / 4.0;
            double complex ref = H[(f0 + n) % n] + fr * (H[(f1 + n) % n] - H[(f0 + n) % n]);
            double d = cabs(cd(est[(f + n) % n]) - ref); if (d > e2) e2 = d;
            double dt = cabs(cd(est[(f + n) % n]) - H[(f + n) % n]); if (dt > e_vs_truth) e_vs_truth = dt;
        }
        CHECK(e2 < 1e-5, "estimate == linear interpolation of the true pilot gains (max err %g)", e2);
        printf("  [info] comb-pilot interpolation error vs true 4-tap channel: max %.4f\n", e_vs_truth);
        CHECK(e_vs_truth > 0.001 && e_vs_truth < 0.2, "interpolation error against the true channel: %g", e_vs_truth);
    }

    /* ===================== symbol timing from the CP, then the whole receive path ===================== */
    {
        int n = 64, cp = 16, search = 2 * (64 + 16);
        static complex_t sym[NMAX], one[NMAX], stream[NMAX], Y[NMAX], est[NMAX], pil[NMAX], blk[NMAX];
        for (int k = 0; k < n; k++) pil[k] = cf(23170.0);
        double complex h[3] = { 1.0, 0.35 * cexp(I * PI_D / 3), 0.15 };
        int worst_late = 0, worst_early = 0, total_wrong = 0;
        for (int trial = 0; trial < 50; trial++) {
            uint8_t bits[2][10];
            for (int s2 = 0; s2 < 2; s2++) for (int b = 0; b < 10; b++) bits[s2][b] = (uint8_t)(lcg_next() >> 3);
            int lead = 3 + (int)(lcg_next() % 60);                  /* unknown start of the burst */
            double eps = 0.3 * frand();                             /* CFO in carrier spacings */
            static double complex tx[NMAX], rx[NMAX];
            for (int i = 0; i < NMAX; i++) tx[i] = 0;
            for (int s2 = 0; s2 < 2; s2++) {
                ofdm_modulate_symbol(bits[s2], n, scratch, sym);
                add_cyclic_prefix(sym, n, cp, one);
                for (int i = 0; i < n + cp; i++) tx[lead + s2 * (n + cp) + i] = cd(one[i]);
            }
            for (int i = 0; i < NMAX; i++) {
                rx[i] = 0;
                for (int l = 0; l < 3; l++) if (i - l >= 0) rx[i] += h[l] * tx[i - l];
                rx[i] *= cexp(I * 2 * PI_D * eps * i / n);
                rx[i] += 8.0 * (frand() + I * frand());             /* noise, about 30 dB down */
                stream[i] = cf(rx[i]);
            }
            int d = ofdm_symbol_timing(stream, lead + cp + 8, n, cp);   /* search up to just past the first symbol */
            (void)search;
            if (d - lead > worst_late) worst_late = d - lead;
            if (lead - d > worst_early) worst_early = lead - d;
            complex_t corr = cfo_estimate_from_cp(&stream[d], n, cp);
            float per_sample = (float)(atan2((double)corr.im, (double)corr.re) / n);
            for (int i = 0; i < n; i++) blk[i] = stream[d + cp - 2 + i];   /* FFT window 2 samples early */
            cfo_correct(blk, n, per_sample);
            fft(blk, Y, n);
            estimate_channel_comb_pilots(Y, pil, est, n);
            int dn = 0;
            for (int k = 0; k < n; k++) {
                if (ofdm_subcarrier_type(k, n) != SC_DATA) continue;
                complex_t q = equalize_subcarrier(Y[k], est[k]);
                int sent = (bits[0][dn / 4] >> ((dn % 4) * 2)) & 3;
                int got = ((q.re < 0) ? 2 : 0) | ((q.im < 0) ? 1 : 0);
                iq_sample_t ref = qpsk_modulate_symbol((uint8_t)sent);
                int want = ((ref.i < 0) ? 2 : 0) | ((ref.q < 0) ? 1 : 0);
                if (got != want) total_wrong++;
                dn++;
            }
        }
        printf("  [info] CP timing over 50 bursts: at most %d samples late, %d early; %d wrong carriers\n", worst_late, worst_early, total_wrong);
        CHECK(worst_late <= 3 && worst_early <= 1, "timing estimate within the channel spread of the true start (late %d, early %d)", worst_late, worst_early);
        CHECK(total_wrong == 0, "timing, CFO, comb pilots and equalizer together decode every data carrier (%d wrong)", total_wrong);
    }

    /* ===================== HB[85] CFO estimate from the cyclic prefix ===================== */
    {
        int n = 64, cp = 16; uint8_t bits[16];
        for (int b = 0; b < 16; b++) bits[b] = (uint8_t)(lcg_next() >> 6);
        static complex_t sym[NMAX], tx_cp[NMAX], rx[NMAX], blk[NMAX];
        ofdm_modulate_symbol(bits, n, scratch, sym);
        add_cyclic_prefix(sym, n, cp, tx_cp);
        for (int k = 0; k < n; k++) Xd[k] = cd(sym[k]);
        naive_dft(Xd, Rd, n, -1);                                   /* transmitted subcarriers */
        static const double eps_list[] = { 0.0, 0.05, -0.1, 0.25, -0.33, 0.45, -0.49 };
        for (unsigned t = 0; t < sizeof eps_list / sizeof *eps_list; t++) {
            double eps = eps_list[t];                               /* frequency offset in subcarrier spacings */
            for (int i = 0; i < n + cp; i++) rx[i] = cf(cd(tx_cp[i]) * cexp(I * 2 * PI_D * eps * i / n));
            complex_t corr = cfo_estimate_from_cp(rx, n, cp);
            double ph = atan2((double)corr.im, (double)corr.re);
            double want = -2.0 * PI_D * eps;                        /* a(i) * conj(a(i)*e^{j 2 pi eps}) = |a|^2 e^{-j 2 pi eps} */
            if (eps == 0.0) want = 0.0;
            CHECK_NEAR(ph, want, 2e-3, "CP correlation phase = -2 pi eps");
            /* feed phase/n to cfo_correct (the intended pairing) and compare with the transmitted subcarriers.
             * What remains is a common phase 2 pi eps cp/n (the symbol starts cp samples into the block). */
            for (int i = 0; i < n; i++) blk[i] = rx[cp + i];
            cfo_correct(blk, n, (float)(ph / n));
            fft(blk, zs, n);
            double cpe = 2.0 * PI_D * eps * cp / n;
            double e = 0, pk = 0;
            for (int k = 0; k < n; k++) { double d = cabs(cd(zs[k]) - Rd[k] * cexp(I * cpe)); if (d > e) e = d; if (cabs(Rd[k]) > pk) pk = cabs(Rd[k]); }
            CHECK(e < 5e-3 * pk, "eps=%+.2f: after cfo_correct(phase/n) every subcarrier equals the transmitted one up to the common phase (err %g, peak %g)", eps, e, pk);
            if (eps != 0.0) {
                /* the opposite sign must make it worse: rotating the wrong way doubles the offset */
                for (int i = 0; i < n; i++) blk[i] = rx[cp + i];
                cfo_correct(blk, n, (float)(-ph / n));
                fft(blk, zs, n);
                double e2 = 0; for (int k = 0; k < n; k++) { double d = cabs(cd(zs[k]) - Rd[k] * cexp(I * cpe)); if (d > e2) e2 = d; }
                CHECK(e2 > 10 * e, "sign convention: the CP phase is the NEGATIVE of the CFO phase; passing -phase/n doubles the offset (err %g vs %g)", e2, e);
            }
        }
        /* float phase accumulation inside cfo_correct over a full 2048-sample block (largest N the listings size for) */
        {
            int nn = 2048; double ps = 2.0 * PI_D * 0.45 / nn;
            for (int i = 0; i < nn; i++) { xs[i].re = 1.0f; xs[i].im = 0.0f; }
            cfo_correct(xs, nn, (float)ps);
            double worst = 0; for (int i = 0; i < nn; i++) { double a = ps * i, d = hypot(xs[i].re - cos(a), xs[i].im - sin(a)); if (d > worst) worst = d; }
            CHECK(worst < 1e-4, "cfo_correct over 2048 samples at 0.45 subcarrier: float phase accumulation error %g rad", worst);
        }
        /* the +-0.5 subcarrier ambiguity stated in the prose: eps = 0.7 is indistinguishable from eps = -0.3 */
        {
            double eps = 0.7;
            for (int i = 0; i < n + cp; i++) rx[i] = cf(cd(tx_cp[i]) * cexp(I * 2 * PI_D * eps * i / n));
            complex_t corr = cfo_estimate_from_cp(rx, n, cp);
            double est_eps = -atan2((double)corr.im, (double)corr.re) / (2 * PI_D);
            CHECK_NEAR(est_eps, -0.3, 2e-3, "eps = 0.7 aliases to the estimate -0.3 (true offset is 1.0 subcarrier larger)");
            /* eps = 1.0 (an integer number of subcarriers) is invisible to the CP correlator */
            for (int i = 0; i < n + cp; i++) rx[i] = cf(cd(tx_cp[i]) * cexp(I * 2 * PI_D * 1.0 * i / n));
            corr = cfo_estimate_from_cp(rx, n, cp);
            CHECK_NEAR(atan2((double)corr.im, (double)corr.re), 0.0, 2e-3, "integer-subcarrier offset gives zero CP phase (needs a pilot/preamble stage, as the prose says)");
        }
    }

    /* ===================== HB[88] PAPR and hard clipping ===================== */
    {
        int n = 64; uint8_t bits[16];
        for (int k = 0; k < n; k++) { scratch[k].re = 1.0f; scratch[k].im = 0.0f; }   /* every carrier in phase */
        (void)bits;
        ifft(scratch, ys, n);
        double p = papr_db(ys, n);
        CHECK_NEAR(p, 10.0 * log10((double)n), 1e-3, "all subcarriers in phase: PAPR = N exactly (prose: 10 log10 N)");
        CHECK(p > 18.0 && p < 18.1, "N=64 worst case is 18.06 dB (prose: 18.1 dB), got %.4f", p);

        n = 256;
        static uint8_t big[64];
        for (int b = 0; b < 64; b++) big[b] = (uint8_t)(lcg_next() >> 5);
        ofdm_modulate_symbol(big, n, scratch, ys);
        double p_before = papr_db(ys, n);
        double rms = 0; for (int i = 0; i < n; i++) rms += (double)ys[i].re * ys[i].re + (double)ys[i].im * ys[i].im; rms = sqrt(rms / n);
        float ceiling = (float)(1.5 * rms);
        for (int i = 0; i < n; i++) zs[i] = ys[i];
        ofdm_clip_papr(zs, n, ceiling);
        double p_after = papr_db(zs, n);
        int over = 0, changed_below = 0, clipped = 0; double worst_phase = 0;
        for (int i = 0; i < n; i++) {
            double m0 = hypot(ys[i].re, ys[i].im), m1 = hypot(zs[i].re, zs[i].im);
            if (m1 > ceiling * (1 + 1e-6)) over++;
            if (m0 <= ceiling) { if (zs[i].re != ys[i].re || zs[i].im != ys[i].im) changed_below++; }
            else { clipped++; double cross = (double)ys[i].re * zs[i].im - (double)ys[i].im * zs[i].re; double ph = fabs(cross) / (m0 * m1); if (ph > worst_phase) worst_phase = ph; }
        }
        CHECK(over == 0, "no clipped sample exceeds the ceiling (%d do)", over);
        CHECK(changed_below == 0, "samples already below the ceiling are untouched (%d changed)", changed_below);
        CHECK(clipped > 0, "test symbol exercises the clipper (%d of %d samples clipped)", clipped, n);
        CHECK(worst_phase < 1e-6, "clipping preserves phase (worst sin(angle) %g)", worst_phase);
        CHECK(p_after < p_before - 0.5, "clipping lowers PAPR: %.2f dB -> %.2f dB", p_before, p_after);
        /* in-band distortion: the FFT of the clipped symbol no longer equals the transmitted subcarriers */
        fft(zs, xs, n);
        for (int k = 0; k < n; k++) Xd[k] = cd(ys[k]);
        naive_dft(Xd, Rd, n, -1);
        double es = 0, rs = 0; for (int k = 0; k < n; k++) { double complex d = cd(xs[k]) - Rd[k]; es += creal(d) * creal(d) + cimag(d) * cimag(d); rs += creal(Rd[k]) * creal(Rd[k]) + cimag(Rd[k]) * cimag(Rd[k]); }
        double evm = 100.0 * sqrt(es / rs);
        printf("  [info] N=256 random QPSK symbol: PAPR %.2f dB -> %.2f dB after clipping at 1.5x rms (%d of %d samples clipped), in-band EVM %.1f %%\n", p_before, p_after, clipped, n, evm);
        CHECK(evm > 1.0 && evm < 60.0, "prose: clipping trades peak reduction for in-band distortion; measured %.1f %% EVM at a 1.5x-rms ceiling", evm);
        /* a ceiling above the peak must be a no-op */
        for (int i = 0; i < n; i++) zs[i] = ys[i];
        ofdm_clip_papr(zs, n, 1e9f);
        CHECK(memcmp(zs, ys, n * sizeof(complex_t)) == 0, "huge ceiling: unchanged");
    }

    /* ===================== HB[89] raised-cosine window with cyclic suffix ===================== */
    {
        int n = 64, cp = 16, W = 8, total = cp + n + W;
        complex_t sym[64 + 16 + 8], orig[64 + 16 + 8];
        for (int i = 0; i < cp + n; i++) { sym[i].re = (float)((i * 37) % 11) - 5.0f; sym[i].im = (float)((i * 13) % 7) - 3.0f; }
        for (int i = 0; i < cp; i++) sym[i] = sym[n + i];          /* the cyclic prefix copies the tail */
        for (int i = cp + n; i < total; i++) { sym[i].re = 99.0f; sym[i].im = 99.0f; }
        memcpy(orig, sym, sizeof sym);
        ofdm_apply_window(sym, n, cp, W);
        CHECK(memcmp(&sym[W], &orig[W], (size_t)(cp + n - W) * sizeof(complex_t)) == 0,
              "the n FFT samples (and the untapered part of the prefix) are untouched");
        double e = 0;
        for (int i = 0; i < W; i++) {
            double r = 0.5 * (1.0 - cos(PI_D * (i + 0.5) / W));
            double d1 = fabs(sym[i].re - r * orig[i].re) + fabs(sym[i].im - r * orig[i].im);
            int t2 = cp + n + W - 1 - i;                        /* suffix sample, falling edge */
            double d2 = fabs(sym[t2].re - r * orig[cp + W - 1 - i].re) + fabs(sym[t2].im - r * orig[cp + W - 1 - i].im);
            if (d1 > e) e = d1;
            if (d2 > e) e = d2;
        }
        CHECK(e < 1e-5, "prefix head rises and the suffix (a copy of the first W samples after the prefix) falls on 0.5(1 - cos(pi (i + 1/2)/W)) (max err %g)", e);
        /* overlap-add: the suffix of one symbol lands on the prefix head of the next */
        double worst = 0;
        for (int k = 0; k < W; k++) {
            double fall = 0.5 * (1.0 - cos(PI_D * (W - 1 - k + 0.5) / W));
            double rise = 0.5 * (1.0 - cos(PI_D * (k + 0.5) / W));
            double dev = fabs(fall + rise - 1.0); if (dev > worst) worst = dev;
        }
        CHECK(worst < 1e-12, "overlapped edges sum to exactly 1 (max deviation %g)", worst);
        /* the FFT of the n samples after the prefix is the same before and after windowing */
        complex_t a[64], b2[64], fa[64], fb[64];
        for (int i = 0; i < n; i++) { a[i] = orig[cp + i]; b2[i] = sym[cp + i]; }
        fft(a, fa, n); fft(b2, fb, n);
        CHECK(memcmp(fa, fb, sizeof fa) == 0, "subcarriers recovered by the receiver's FFT are unchanged by the taper");
    }
    TEST_DONE("test_D_ofdm");
}
