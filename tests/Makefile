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
COMP_SRCS    = test_compressor.c ../App/SDR/sdr_compressor.c
CMSIS        = ../Middlewares/Third_Party/ARM_CMSIS
BINS = test_nvram test_hm_key test_pca9535 test_cobs test_compressor
CODEC_SRCS   = test_codec.c ../Devices/drv_codec.c
AGC_SRCS     = test_agc.c ../App/SDR/sdr_agc.c \
               $(CMSIS)/Source/SupportFunctions/arm_copy_f32.c \
               $(CMSIS)/Source/BasicMathFunctions/arm_scale_f32.c
STATE_SRCS   = test_radio_state.c ../App/app_radio_state.c
BINS += test_codec test_agc test_radio_state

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

# stubs_codec: the HAL types and Core headers drv_codec.c names. It comes first
# so its stm32h7xx_hal.h is the one the Platform headers pick up.
test_codec: $(CODEC_SRCS) $(wildcard stubs_codec/*.h) ../Devices/drv_codec.h
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE -DBSP_LOG_MAX_LEVEL=0 -DBSP_PROF_ENABLE=0 -Istubs_codec \
	    $(INCLUDES) -o $@ $(CODEC_SRCS) -lm

# stubs_comp and __GNUC_PYTHON__ as for test_compressor below.
# -Wno-ignored-qualifiers: sdr_spectrum.h returns a const bool.
test_agc: $(AGC_SRCS)
	$(CC) $(CFLAGS) -Wno-ignored-qualifiers -D_DEFAULT_SOURCE -D__GNUC_PYTHON__ -DBSP_LOG_MAX_LEVEL=0 \
	    -Istubs_comp -I../App -I../App/SDR $(INCLUDES) -I$(CMSIS)/Include -I$(CMSIS)/PrivateInclude \
	    -o $@ $(AGC_SRCS) -lm

test_radio_state: $(STATE_SRCS)
	$(CC) $(CFLAGS) -Wno-ignored-qualifiers -D_DEFAULT_SOURCE -D__GNUC_PYTHON__ -DBSP_LOG_MAX_LEVEL=0 \
	    -Istubs_comp -I../App -I../App/SDR $(INCLUDES) -I$(CMSIS)/Include -I$(CMSIS)/PrivateInclude \
	    -o $@ $(STATE_SRCS) -lm

# stubs_comp: empty IRQ guards. -D__GNUC_PYTHON__ makes CMSIS's arm_math.h build on the host.
test_compressor: $(COMP_SRCS)
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE -D__GNUC_PYTHON__ -DBSP_LOG_MAX_LEVEL=0 -Istubs_comp -I../App -I../App/SDR \
	    $(INCLUDES) -I$(CMSIS)/Include -I$(CMSIS)/PrivateInclude -o $@ $(COMP_SRCS) -lm

run: $(BINS)
	./test_nvram
	./test_hm_key
	./test_pca9535
	./test_cobs
	./test_codec
	./test_agc
	./test_radio_state
	./test_compressor

clean:
	rm -f $(BINS)
