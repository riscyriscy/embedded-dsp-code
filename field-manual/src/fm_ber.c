/* BER counter, required-bits estimate, I/Q UART dump.
 * Source: Field Manual, Chapter 10. */
#include <math.h>
#include "fm_ber.h"

void ber_test_bit(ber_counter_t *ber, uint8_t tx_bit, uint8_t rx_bit) {
    ber->bits_tested++;
    if (tx_bit != rx_bit) ber->bit_errors++;
}

// -1 until a first bit has been tested, in place of 0/0.
double ber_current_rate(const ber_counter_t *ber) {
    if (ber->bits_tested == 0) return -1.0;
    return (double)ber->bit_errors / (double)ber->bits_tested;
}

uint64_t required_bits_for_ber_confidence(double target_ber, uint32_t min_errors_wanted) {
    return (uint64_t)ceil(min_errors_wanted / target_ber);
}

void dump_iq_buffer_uart(int32_t *i_samples, int32_t *q_samples, int count) {
    for (int n = 0; n < count; n++)
        printf("%ld,%ld\n", (long)i_samples[n], (long)q_samples[n]);
}
