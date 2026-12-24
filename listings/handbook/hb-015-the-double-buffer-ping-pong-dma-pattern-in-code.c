/*
 * Embedded DSP Handbook, Chapter 4: Embedded DSP System Checklist and Lab 0 / The double-buffer (ping-pong) DMA pattern, in code
 * Listing 16 of 126 (index 15, counting from 0 in book order), corrected since the 1.0 edition of the book.
 * Status: tested | Built as: examples/hb_ping_pong_dma.c tests/shims/hbA_stm32_hal_stub.h | Checked by: tests/test_A_dma.c (29 checks): callbacks, no-copy pointers, gap-free stream via a DMA model, overrun drop-and-count, hand-off inside a masked section
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 * In the book (November 2026), HAL_ADC_ConvCpltCallback is replaced by a comment that points to Field Manual listing fm-003. The text below is the full listing, kept so the compiled module still matches it.
 */
#define BLOCK_SIZE 128
// Aligned to a 32-byte cache line, with each half a whole number of lines, so that a Cortex-M7
// can invalidate one half without touching its neighbors.
static int16_t adc_dma_buffer[2 * BLOCK_SIZE] __attribute__((aligned(32)));  // circular, two halves
_Static_assert(BLOCK_SIZE * sizeof(int16_t) % 32 == 0, "each half is whole cache lines");

static int16_t * volatile ready_block = NULL;  // the POINTER is volatile: the ISR writes it
static volatile bool block_busy = false;       // true while process_block() owns a half
volatile uint32_t adc_overrun_count = 0;       // blocks dropped or overwritten in use

// DMA half-transfer callback: fires when the DMA has just finished filling the FIRST half,
// meaning the DMA is now writing into the second half and the first half is safe to read.
void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc) {
    if (ready_block != NULL || block_busy) adc_overrun_count++;   // the main loop is behind
    ready_block = &adc_dma_buffer[0];
}

// DMA transfer-complete callback: fires when the DMA has just finished filling the SECOND
// half (and, since the DMA is circular, has wrapped back to refilling the first half).
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc) {
    if (ready_block != NULL || block_busy) adc_overrun_count++;   // same check, other half
    ready_block = &adc_dma_buffer[BLOCK_SIZE];
}

// Main loop: process whichever half was last marked ready, while the DMA silently fills
// the other half in the background. No copying, no gaps, no samples dropped between blocks.
void main_loop_process_audio(void) {
    if (ready_block != NULL) {
        // Read-and-clear with interrupts masked: a callback landing between
        // the two statements would have its block overwritten by NULL,
        // neither processed nor counted.
        uint32_t primask = __get_PRIMASK();
        __disable_irq();
        int16_t *block = ready_block;
        ready_block = NULL;
        block_busy = true;
        __set_PRIMASK(primask);
        process_block(block, BLOCK_SIZE);   // your filter/demodulator chain, Chapters 2-12
        block_busy = false;
    }
}
