# The Embedded DSP Field Manual: code

Host-buildable C for every listing in *The Embedded DSP Field Manual* (C. Paul Gordon, Embedded Think). Plain C11, no dependencies beyond a C compiler and `make`
(`python3` with `numpy` and `scipy` only for `make check-generated`).

```
make test            # build and run all 10 test programs, no hardware needed
make check-generated # regenerate coefficient/table headers from tools/*.py and diff
make sanitize        # same tests under AddressSanitizer + UBSan
```

| Directory | Contents |
|---|---|
| `include/`, `src/` | The book's library code: Q-format macros, ADC to Q15, FIR, biquad, simple filters, CIC and its output scaling, Goertzel, NCO and mixer, QPSK, AGC, timing, Costas, loops, lock, signal gate, bring-up state machine, FEC with a Viterbi decoder, BER, RF helpers, differential QPSK coding, the loopback chain. |
| `examples/` | `lab0.c` (Lab 0), `ping_pong_dma.c` (double-buffer DMA pattern) `loopback_init.c` (the Chapter 10 reset values and Chapter 6 Costas gains) and `biquad_df1.c` (the CMSIS-DSP Direct Form I biquad; needs CMSIS-DSP, so the host tests skip it). |
| `tests/` | Host tests with golden vectors. |
| `tools/` | The book's Python design scripts (FIR, RRC, NCO table). |
| `bench/` | Appendix A: instructions per call of every stage on a Cortex-M4F model (QEMU mps2-an386), the Chapter 12 shift and Q15 product check, and the tests built for the Cortex-M4F. Needs `arm-none-eabi-gcc` and `qemu-system-arm`; see `bench/README.md`. |

## Layout notes

* Each chapter's listings are split into a header (`include/fm_*.h`: types, macros, prototypes) and a source file (`src/fm_*.c`: function bodies), with the standard includes added.
* The coefficient and table headers in `include/generated/` are the output of `tools/design_filter.py`, `design_rrc.py` and `design_nco_table.py`; `make check-generated` regenerates them and diffs against the committed copies.
* `examples/ping_pong_dma.c` is reference code for a real board; on the host it is built against `tests/shims/stm32_hal_stub.h`. `tests/shims/arm_math.h` is a naive implementation of the few CMSIS-DSP calls Lab 0 uses, so `examples/lab0.c` runs on the host. Neither is CMSIS.
* The Chapter 9 encoder uses masks `0x4F` and `0x6D`: the register shifts the newest bit in at bit 0, so these are the 171/133 octal generators written bit-reversed.
* `LLR_SCALE_Q` (Chapter 9) is 16384, i.e. 0.5 in Q15.

## Test results (as last run)

| Program | Checks | Covers |
|---|---|---|
| `test_filters` | 197 | FIR incl. the Chapter 2 golden vector, Q-format, biquad, simple filters, the notch over sample rates, levels and Q, the two Q15 product roundings in a feedback loop, ADC conversion (all 4096 codes), DC blocker (either sign of DC, zero-mean input, double-precision reference), Goertzel, CIC (bit-exact vs boxcar cubed; a DC input that runs past 2^32 with every integrator checked against its exact running sum; output scaling to Q15), interpolation |
| `test_nco_qpsk` | 620 | NCO, mixer, QPSK map and slice, AGC (step units, closed-loop settling), timing, Costas detector, Q16 gain macros and a 64-bit loop pull-in against the linear model, lock detector, carrier-offset helpers |
| `test_lab0` | 5 | Lab 0 peak at the expected bin (against a naive-DFT shim) |
| `test_fec` | 20 | Convolutional encoder against the 171/133 octal definition, impulse response, golden vector; ACS step in a harness decoder; LLR signs; `viterbi_decode_step()` on a clean channel and against hard decisions on a noisy one |
| `test_dma` | 11 | Ping-pong buffer hand-off, including a half that completes while the other is being processed |
| `test_chain` | 27 | Full loopback receiver at 4 samples/symbol on a generated signal (`tests/fixture4.h`): no error floor with the loops off, 2000-symbol runs with fractional timing offsets and -45 to +60 Hz carrier offsets, a 200 ppm sample-clock offset over 4000 symbols, a timing-loop-off control, AGC, Costas and timing gains |
| `test_gate` | 8 | Signal-presence gate (noise, signal, short fade, loss), gain and loops held on noise, AGC lock declared once the gain stops moving |
| `test_diffq` | 6 | Differential QPSK coding: the Chapter 6 vector, decoding at all four rotations, one error spoiling two data dibits |
| `test_bringup` | 13 | Bring-up state machine on the loopback signal: two bursts in noise, each stage in order, return to the start when the signal goes, no bit errors while tracking, a fresh start when a loop does not lock in time |
| `test_vectors` | the book's own harness | "ALL VECTORS OK" |

All 10 pass with `-Wall -Wextra -Wpedantic` and zero warnings, and under ASan+UBSan. "Pass" means the code does what **this repo's tests say**, not that it was validated on hardware.

## What is not tested

Vendor HAL material and CMSIS calls are reference-only. The stage costs in `bench/` are instruction counts on a QEMU model, not cycles measured on a board. The loopback fixture is ours (the book does not print its test signal), so `test_chain` is an algorithm check, not a bit-exact vector: on it the decoded data has no bit errors after acquisition (scored from the 400th decision) in any of the runs listed above. The receiver samples a real input at 4 samples/symbol; at 2 samples/symbol a real input aliases its band edges, which costs about 0.5% of the bits on a clean signal and leaves Gardner nothing to steer by.
