/*
 * Embedded DSP Handbook, Chapter 2: FIR and IIR Filters / The float sibling: denormals in a decaying IIR or AGC state
 * Listing 8 of 126 (index 7, counting from 0 in book order), exactly as it appears in the book.
 * Status: reference-only | Built as: reference/hb_fpu_flush_to_zero.c | Checked by: CMSIS core_cm4.h (__get_FPSCR/__set_FPSCR, FPU->FPDSCR); the premise (denormals in a decaying biquad, FZ flushes them) is exercised on the host FPU (x86 MXCSR.FTZ analogue) in tests/test_A_filters.c
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Flush-to-zero (FZ, bit 24 of FPSCR) replaces subnormal inputs and results with zero.
// Set it once at startup, before any filter runs:
#include "stm32f4xx.h"  // or your part's device header (it brings in the CMSIS core)

void enable_fpu_flush_to_zero(void) {
    uint32_t fpscr = __get_FPSCR();
    fpscr |= (1u << 24);      // FZ
    __set_FPSCR(fpscr);
    FPU->FPDSCR |= FPU_FPDSCR_FZ_Msk;   // the default that interrupt handlers get
}
