/* Chapter 6 golden vector: differential QPSK coding (fm_diffq.c). */
#include <stdint.h>
#include "check.h"
#include "fm_diffq.h"

/* +90 degree rotation of a Gray dibit: 00 -> 10 -> 11 -> 01 -> 00 (what a Costas loop locked a quarter turn away does). */
static uint8_t rot90(uint8_t d) { static const uint8_t next[4] = { 2, 0, 3, 1 }; return next[d & 3]; }

int main(void) {
    const uint8_t data[8] = { 1, 1, 1, 1, 2, 2, 3, 3 };
    const uint8_t want_tx[8] = { 1, 3, 2, 0, 2, 3, 0, 3 };   /* the book's printed vector */
    uint8_t tx[8];
    diff_qpsk_t enc = { 0 };
    for (int k = 0; k < 8; k++) tx[k] = diff_qpsk_encode(&enc, data[k]);
    int ok = 1; for (int k = 0; k < 8; k++) ok &= (tx[k] == want_tx[k]);
    printf("  tx: %u %u %u %u %u %u %u %u\n", tx[0], tx[1], tx[2], tx[3], tx[4], tx[5], tx[6], tx[7]);
    CHECK(ok, "encoder output matches the printed vector");
    for (int r = 0; r < 4; r++) {                  /* any lock point: every symbol after the first decodes */
        diff_qpsk_t dec = { 0 }; int good = 1;
        for (int k = 0; k < 8; k++) {
            uint8_t rx = tx[k]; for (int j = 0; j < r; j++) rx = rot90(rx);
            uint8_t d = diff_qpsk_decode(&dec, rx);
            if (k > 0 && d != data[k]) good = 0;
            if (k == 0 && r == 0 && d != data[0]) good = 0;
        }
        CHECK(good, "rotation by %d quarter turns: symbols 1..7 decode correctly", r);
    }
    /* one wrong channel decision corrupts exactly two data dibits */
    diff_qpsk_t dec = { 0 }; int bad = 0;
    for (int k = 0; k < 8; k++) { uint8_t rx = (k == 3) ? rot90(tx[k]) : tx[k]; if (diff_qpsk_decode(&dec, rx) != data[k]) bad++; }
    CHECK(bad == 2, "one channel error -> %d data errors (expected 2)", bad);
    TEST_DONE("test_diffq");
}
