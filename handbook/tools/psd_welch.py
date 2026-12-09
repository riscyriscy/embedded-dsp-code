# psd_welch.py - averaged spectrum (Welch) of an rtl_sdr capture: 8-bit unsigned I/Q pairs
import sys
import numpy as np
import scipy.signal as sig

fs = 2.4e6                                       # the -s value given to rtl_sdr
raw = np.fromfile(sys.argv[1], dtype=np.uint8).astype(np.float32)
x = (raw[0::2] - 127.5) + 1j * (raw[1::2] - 127.5)   # I, Q, offset binary
x -= x.mean()                                    # remove the capture's DC offset
f, pxx = sig.welch(x, fs=fs, window="hann", nperseg=4096, noverlap=2048,
                   return_onesided=False, detrend=False)
f, pxx = np.fft.fftshift(f), np.fft.fftshift(pxx)
db = 10 * np.log10(pxx)
k = np.argmax(db)
floor = np.median(db)
print(f"{(len(x) - 2048) // 2048} segments, RBW {1.5 * fs / 4096:.0f} Hz")
print(f"peak at {f[k] / 1e3:+.1f} kHz from the tuned frequency, {db[k] - floor:.1f} dB above the median floor")
