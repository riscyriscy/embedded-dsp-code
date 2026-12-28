/*
 * Embedded DSP Field Manual, Chapter 11: FMAC and CMSIS-DSP Cheat Sheet / FMAC: the practical shape
 * Listing 56 of 72 (index 55, counting from 0 in book order), exactly as it appears in the book.
 * Status: reference-only | Built as: (not built) | Checked by: STM32 FMAC HAL configuration; needs the vendor HAL
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
#define HEADROOM 16   // room in the input and output buffers for samples in flight

hfmac.Instance = FMAC;
HAL_FMAC_Init(&hfmac);

// X2 (coefficients), X1 (input) and Y (output) share the FMAC's 256-word local memory.
FMAC_FilterConfigTypeDef cfg = {
    .CoeffBaseAddress = 0, .CoeffBufferSize = FILTER_TAPS,
    .InputBaseAddress = FILTER_TAPS, .InputBufferSize = FILTER_TAPS + HEADROOM,
    .OutputBaseAddress = 2 * FILTER_TAPS + HEADROOM, .OutputBufferSize = HEADROOM,
    .InputThreshold = FMAC_THRESHOLD_1, .OutputThreshold = FMAC_THRESHOLD_1,
    .pCoeffB = fir_coeffs_q15, .CoeffBSize = FILTER_TAPS, .pCoeffA = NULL, .CoeffASize = 0,
    .Filter = FMAC_FUNC_CONVO_FIR,           // or FMAC_FUNC_IIR_DIRECT_FORM_1
    .InputAccess = FMAC_BUFFER_ACCESS_DMA, .OutputAccess = FMAC_BUFFER_ACCESS_DMA,
    .Clip = FMAC_CLIP_ENABLED,               // saturate rather than wrap
    .P = FILTER_TAPS, .R = GAIN_SHIFT,
};
static int16_t zero_history[HEADROOM];
HAL_FMAC_FilterConfig(&hfmac, &cfg);
HAL_FMAC_FilterPreload(&hfmac, NULL, 0, zero_history, HEADROOM);
HAL_FMAC_FilterStart(&hfmac, output_buffer, &output_size);   // starts the filter and the output DMA
HAL_FMAC_AppendFilterData(&hfmac, input_buffer, &input_size);  // feeds X1; no input, no output
