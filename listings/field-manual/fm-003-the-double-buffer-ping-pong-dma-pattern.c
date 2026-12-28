/*
 * Embedded DSP Field Manual, Chapter 1: Sampling, Q-Format, and DMA / The double-buffer (ping-pong) DMA pattern
 * Listing 4 of 72 (index 3, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: examples/ping_pong_dma.c | Checked by: tests/test_dma.c
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
#define BLOCK_SIZE 256                       // matches Lab 0's LAB0_N below
// Aligned to a 32-byte cache line, with each half a whole number of lines, so that a Cortex-M7
// can invalidate one half without touching its neighbors.
static int16_t adc_dma_buffer[2 * BLOCK_SIZE] __attribute__((aligned(32)));  // circular, two halves
_Static_assert(BLOCK_SIZE * sizeof(int16_t) % 32 == 0, "each half is whole cache lines");
static int16_t * volatile ready_block = NULL;   // the POINTER is volatile: the ISR writes it
static volatile bool block_busy = false;         // true while process_block() owns a half
volatile uint32_t adc_overrun_count = 0;         // blocks dropped or overwritten in use

static void adc_half_done(int16_t *half) {
    if (ready_block != NULL || block_busy) adc_overrun_count++;   // the main loop is behind
    ready_block = half;
}
// The HAL calls these when DMA finishes the first half and then the second half
void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *h) { adc_half_done(&adc_dma_buffer[0]); }
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *h) { adc_half_done(&adc_dma_buffer[BLOCK_SIZE]); }

void main_loop_process_audio(void) {
    __disable_irq();                               // take the pointer and mark it busy as one step
    int16_t *block = ready_block;
    ready_block = NULL;
    block_busy = (block != NULL);
    __enable_irq();
    if (block != NULL) {
        process_block(block, BLOCK_SIZE);          // your chain - the rest of this book
        block_busy = false;
    }
}
