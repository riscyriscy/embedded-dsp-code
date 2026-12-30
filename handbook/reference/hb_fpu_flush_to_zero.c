/* Source: Embedded DSP Handbook, Chapter 2 (The float sibling: denormals in a decaying IIR or AGC state).
 * MIT License.
 * Listing HB[7]; reference only (needs CMSIS core_cm4.h: __get_FPSCR/__set_FPSCR, FPU->FPDSCR).  NOT built. */
// Flush-to-zero (FZ, bit 24 of FPSCR) replaces subnormal inputs and results with zero.
// Set it once at startup, before any filter runs:
#include "stm32f4xx.h"  // or your part's device header (it brings in the CMSIS core)

void enable_fpu_flush_to_zero(void) {
    uint32_t fpscr = __get_FPSCR();
    fpscr |= (1u << 24);      // FZ
    __set_FPSCR(fpscr);
    FPU->FPDSCR |= FPU_FPDSCR_FZ_Msk;   // the default that interrupt handlers get
}
