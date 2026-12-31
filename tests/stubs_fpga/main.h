/* Host stand-in for Core/Inc/main.h: the FPGA bus pins, on a port in memory. */
#pragma once

#include <stdint.h>

typedef struct {
    volatile uint32_t MODER;
    volatile uint32_t IDR;
    volatile uint32_t BSRR;
} GPIO_TypeDef;

extern GPIO_TypeDef g_test_gpioe;

#define GPIOE (&g_test_gpioe)

#define FPGA_DATA_0_Pin   ((uint16_t)0x0001u)
#define FPGA_DATA_1_Pin   ((uint16_t)0x0002u)
#define FPGA_DATA_2_Pin   ((uint16_t)0x0004u)
#define FPGA_DATA_3_Pin   ((uint16_t)0x0008u)
#define FPGA_DATA_4_Pin   ((uint16_t)0x0010u)
#define FPGA_DATA_5_Pin   ((uint16_t)0x0020u)
#define FPGA_DATA_6_Pin   ((uint16_t)0x0040u)
#define FPGA_DATA_7_Pin   ((uint16_t)0x0080u)
#define FPGA_STROBE_0_Pin ((uint16_t)0x0100u)
#define FPGA_STROBE_1_Pin ((uint16_t)0x0200u)
#define FPGA_IRQ_Pin      ((uint16_t)0x0400u)
