# Embedded DSP Field Manual, Chapter 5: I/Q and the Demod Chain / Four samples per symbol at the ADC, two after the mixer
# Listing 62 of 64 (index 61, added in December 2026; in book order it follows index 28), exactly as it appears in the book.
# Status: not-code | Built as: tools/design_decim.py | Checked by: Python tool; regeneration checked by `make check-generated`
# MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
# design_decim.py - run once offline, whenever the sample rate or symbol rate changes
# Lowpass for the decimate-by-2 stage after the mixer: 38.4 kHz in, 19.2 kHz out.
# Pass the QPSK band (|f| <= (1 + alpha) / 2 * 9600 = 6480 Hz) and stop everything that
# folds onto it after decimation (19200 - 6480 = 12720 Hz and up), which includes the
# mixer's image at 2 * fc = 19200 Hz.
import scipy.signal as sig
import numpy as np

taps = sig.remez(19, [0, 6480, 12720, 19200], [1, 0], fs=38400)
q15 = np.clip(np.round(taps * 32768), -32768, 32767).astype(np.int16)

with open("decim_coeffs.h", "w") as f:
    f.write("static const int16_t decim_coeffs_q15[FIR_TAPS] = {\n    ")
    f.write(", ".join(str(c) for c in q15))
    f.write("\n};\n")
