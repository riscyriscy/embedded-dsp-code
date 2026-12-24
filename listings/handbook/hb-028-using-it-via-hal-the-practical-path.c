/*
 * Embedded DSP Handbook, Chapter 6: STM32 FMAC (Filter Math Accelerator) / Using it via HAL (the practical path)
 * Listing 29 of 126 (index 28, counting from 0 in book order), exactly as it appears in the book.
 * Status: reference-only | Built as: reference/hb_fmac_hal_config.c | Checked by: STM32 HAL FMAC configuration (placeholders left unfilled in the book, HAL types not available)
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// The STM32G4 FMAC HAL workflow. The three buffers share the FMAC's 256-word local memory:
// X2 (coefficients) first, then X1 (input), then Y (output).
#define FILTER_TAPS  64
#define HEADROOM     16   // room in X1 and Y for samples in flight
#define GAIN_SHIFT   0    // output gain of 2^R; raise it if the coefficients were scaled down
#define OUTPUT_BUFFER_SIZE 256   // your output block

// 1. Enable the FMAC clock and init the handle (DMA channels linked in HAL_FMAC_MspInit)
hfmac.Instance = FMAC;
HAL_FMAC_Init(&hfmac);

// 2. Fill in a filter configuration struct
FMAC_FilterConfigTypeDef sFmacConfig = { 0 };
sFmacConfig.CoeffBaseAddress  = 0;                              // X2: words 0 to 63
sFmacConfig.CoeffBufferSize   = FILTER_TAPS;
sFmacConfig.InputBaseAddress  = FILTER_TAPS;                    // X1: words 64 to 143
sFmacConfig.InputBufferSize   = FILTER_TAPS + HEADROOM;
sFmacConfig.InputThreshold    = FMAC_THRESHOLD_1;               // watermark for DMA/IRQ requests
sFmacConfig.OutputBaseAddress = 2 * FILTER_TAPS + HEADROOM;     // Y: words 144 to 159
sFmacConfig.OutputBufferSize  = HEADROOM;
sFmacConfig.OutputThreshold   = FMAC_THRESHOLD_1;
sFmacConfig.pCoeffB    = fir_coeffs_q15;                        // your quantized Q1.15 taps
sFmacConfig.CoeffBSize = FILTER_TAPS;
sFmacConfig.pCoeffA    = NULL;                                  // no feedback for FIR
sFmacConfig.CoeffASize = 0;
sFmacConfig.Filter     = FMAC_FUNC_CONVO_FIR;                   // FMAC_FUNC_IIR_DIRECT_FORM_1 for IIR
sFmacConfig.InputAccess  = FMAC_BUFFER_ACCESS_DMA;
sFmacConfig.OutputAccess = FMAC_BUFFER_ACCESS_DMA;
sFmacConfig.Clip = FMAC_CLIP_ENABLED;                           // saturate rather than wrap
sFmacConfig.P = FILTER_TAPS;                                    // number of B coefficients
sFmacConfig.Q = 0;                                              // no A coefficients
sFmacConfig.R = GAIN_SHIFT;

HAL_FMAC_FilterConfig(&hfmac, &sFmacConfig);

// 3. Preload the Y buffer with zeros. For IIR this is the output history.
static int16_t zero_history[HEADROOM];
HAL_FMAC_FilterPreload(&hfmac, NULL, 0, zero_history, HEADROOM);

// 4. Start the filter - it now runs continuously via DMA
uint16_t output_size = OUTPUT_BUFFER_SIZE;
HAL_FMAC_FilterStart(&hfmac, output_buffer, &output_size);

// 5. Feed new samples as they arrive (if not fully DMA-driven end to end)
HAL_FMAC_AppendFilterData(&hfmac, new_input_samples, &input_size);
