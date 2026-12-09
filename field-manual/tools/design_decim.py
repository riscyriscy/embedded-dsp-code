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
