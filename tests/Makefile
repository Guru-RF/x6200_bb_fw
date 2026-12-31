# Host-side self-tests. No hardware, no HAL: the real Devices sources are
# compiled against a mock BSP, or are pure logic with no BSP at all.
#
#   make -C tests run

CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Werror -O2
INCLUDES = -I../Devices -I../Platform -Istubs

NVRAM_SRCS   = test_nvram.c ../Devices/drv_nvram.c ../Devices/drv_eeprom.c
HM_KEY_SRCS  = test_hm_key.c ../Devices/drv_hm_key_decode.c
PCA9535_SRCS = test_pca9535.c ../Devices/drv_pca9535.c
COBS_SRCS    = test_cobs.c ../App/app_cobs.c
BINS = test_nvram test_hm_key test_pca9535 test_cobs test_rx_stream

# Receive stream: the real FPGA driver and raw consumers, and the CMSIS-DSP
# kernels the spectrum calls. __GNUC_PYTHON__ is the CMSIS-DSP switch for a
# build without CMSIS-Core.
CMSIS = ../Middlewares/Third_Party/ARM_CMSIS
RX_STREAM_SRCS = test_rx_stream.c \
    ../App/SDR/sdr_rx.c ../App/SDR/sdr_spectrum.c \
    ../App/SDR/sdr_iir_decim.c \
    $(CMSIS)/Source/BasicMathFunctions/arm_mult_f32.c \
    $(CMSIS)/Source/CommonTables/arm_common_tables.c \
    $(CMSIS)/Source/CommonTables/arm_const_structs.c \
    $(CMSIS)/Source/FilteringFunctions/arm_biquad_cascade_df1_f32.c \
    $(CMSIS)/Source/FilteringFunctions/arm_biquad_cascade_df1_init_f32.c \
    $(CMSIS)/Source/SupportFunctions/arm_copy_f32.c \
    $(CMSIS)/Source/SupportFunctions/arm_fill_f32.c \
    $(CMSIS)/Source/TransformFunctions/arm_bitreversal2.c \
    $(CMSIS)/Source/TransformFunctions/arm_cfft_f32.c \
    $(CMSIS)/Source/TransformFunctions/arm_cfft_init_f32.c \
    $(CMSIS)/Source/TransformFunctions/arm_cfft_radix8_f32.c \
    $(CMSIS)/Source/WindowFunctions/arm_hanning_f32.c
RX_STREAM_INCLUDES = -Istubs_fpga -I../App -I../App/SDR $(INCLUDES) \
    -I$(CMSIS)/Include -I$(CMSIS)/PrivateInclude
RX_STREAM_DEFS = -D_DEFAULT_SOURCE -D__GNUC_PYTHON__ \
    -DBSP_LOG_MAX_LEVEL=0 -DBSP_PROF_ENABLE=0

.PHONY: all run clean

all: $(BINS)

test_nvram: $(NVRAM_SRCS)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $(NVRAM_SRCS)

test_hm_key: $(HM_KEY_SRCS)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $(HM_KEY_SRCS)

test_pca9535: $(PCA9535_SRCS)
	$(CC) $(CFLAGS) -DBSP_LOG_MAX_LEVEL=0 $(INCLUDES) -o $@ $(PCA9535_SRCS)

test_cobs: $(COBS_SRCS)
	$(CC) $(CFLAGS) -I../App $(INCLUDES) -o $@ $(COBS_SRCS)

# test_rx_stream.c includes drv_fpga.c itself, to move its sample count.
# -Wno-ignored-qualifiers: sdr_spectrum.h returns a const float.
# -Wno-maybe-uninitialized: update_filters() in sdr_spectrum.c leaves the band
# unset for a modulation outside the enum.
test_rx_stream: $(RX_STREAM_SRCS) ../Devices/drv_fpga.c $(wildcard stubs_fpga/*.h)
	$(CC) $(CFLAGS) -Wno-ignored-qualifiers -Wno-maybe-uninitialized \
	    $(RX_STREAM_DEFS) $(RX_STREAM_INCLUDES) -o $@ $(RX_STREAM_SRCS) -lm

run: $(BINS)
	./test_nvram
	./test_hm_key
	./test_pca9535
	./test_cobs
	./test_rx_stream

clean:
	rm -f $(BINS)
