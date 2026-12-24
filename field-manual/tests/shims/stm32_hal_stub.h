/* TEST-ONLY stub: the one HAL type the ping-pong DMA listing needs to compile on a host. */
#ifndef SHIM_HAL_STUB_H
#define SHIM_HAL_STUB_H
typedef struct { int unused; } ADC_HandleTypeDef;
static inline void __disable_irq(void) {}   /* CMSIS intrinsics on a target */
static inline void __enable_irq(void) {}
#endif
