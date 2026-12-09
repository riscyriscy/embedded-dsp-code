/* Source: Embedded DSP Handbook, Chapter 17 (LoRa / LoRaWAN: demodulating a LoRa symbol).
 * Dechirp, FFT, peak bin. Uses fft() from Chapter 7 (src/hb_fft.c). MIT License. */
#ifndef HB_LORA_H
#define HB_LORA_H

#include <stdint.h>
#include <math.h>
#include "hb_fft.h"

#define LORA_SF 7                      // spreading factor: 7 to 12
#define LORA_N  (1 << LORA_SF)         // chips (and samples) per symbol

void lora_make_upchirp(complex_t *chirp);
void lora_modulate_symbol(const complex_t *upchirp, int symbol, complex_t *out);
int lora_demod_symbol(const complex_t *rx, const complex_t *upchirp, complex_t *work);

#endif /* HB_LORA_H */
