/* Host stand-in for the HAL header the Platform headers include. The macro
 * matches CMSIS-DSP's own definition for a host build word for word, so either
 * header may come first. */
#pragma once

#include <stdint.h>

#define __STATIC_FORCEINLINE static inline __attribute__((always_inline))

typedef struct {
    volatile uint32_t CYCCNT;
} DWT_Type;

extern DWT_Type *DWT;
