# make_test_capture.py - writes a synthetic rtl_sdr-format capture for tools/psd_welch.py:
# 2.4 MS/s, 409600 I/Q pairs, a tone at +200 kHz (amplitude 40 counts) in Gaussian noise
# (3 counts rms per rail), offset binary around 127.5, clipped to 0..255.
import sys
import numpy as np
rng = np.random.default_rng(2026)
fs, n = 2.4e6, 409600
t = np.arange(n) / fs
z = 40 * np.exp(2j * np.pi * 200e3 * t) + 3 * (rng.standard_normal(n) + 1j * rng.standard_normal(n))
iq = np.empty(2 * n)
iq[0::2], iq[1::2] = z.real + 127.5, z.imag + 127.5
np.clip(np.round(iq), 0, 255).astype(np.uint8).tofile(sys.argv[1])
