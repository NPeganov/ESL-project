PROJECT_NAME     := blinky_pca10059_mbr
TARGETS          := nrf52840_xxaa
OUTPUT_DIRECTORY := _build
DFU_PACKAGE      := $(OUTPUT_DIRECTORY)/nrf52840_xxaa.dfu
DFU_PORT         ?= /dev/ttyACM0
USB_LOGGER_ENABLED ?= 1
ESTC_USB_CLI_ENABLED ?= 1
ESTC_FLASH_STORAGE_POC_ENABLED ?= 0
ESTC_COLORS_COLLECTION_TEST_ENABLED ?= 0


SDK_ROOT ?= ../esl-nsdk
PROJ_DIR := src

$(OUTPUT_DIRECTORY)/nrf52840_xxaa.out: \
  LINKER_SCRIPT  := blinky_gcc_nrf52.ld

# Source files common to all targets
SRC_FILES += \
  $(SDK_ROOT)/modules/nrfx/drivers/src/nrfx_gpiote.c \
  $(SDK_ROOT)/modules/nrfx/drivers/src/nrfx_pwm.c \
  $(SDK_ROOT)/components/libraries/timer/app_timer2.c \
  $(SDK_ROOT)/modules/nrfx/drivers/src/nrfx_clock.c \
  $(SDK_ROOT)/modules/nrfx/drivers/src/nrfx_power.c \
  $(SDK_ROOT)/modules/nrfx/drivers/src/nrfx_usbd.c \
  $(SDK_ROOT)/modules/nrfx/soc/nrfx_atomic.c \
  $(SDK_ROOT)/integration/nrfx/legacy/nrf_drv_clock.c \
  $(SDK_ROOT)/integration/nrfx/legacy/nrf_drv_power.c \
  $(SDK_ROOT)/components/libraries/timer/drv_rtc.c \
  $(SDK_ROOT)/components/libraries/ringbuf/nrf_ringbuf.c \
  $(SDK_ROOT)/components/libraries/atomic/nrf_atomic.c \
  $(SDK_ROOT)/components/libraries/atomic_fifo/nrf_atfifo.c \
  $(SDK_ROOT)/components/libraries/sortlist/nrf_sortlist.c \
  $(SDK_ROOT)/components/libraries/util/app_util_platform.c \
  $(SDK_ROOT)/components/libraries/util/app_error.c \
  $(SDK_ROOT)/components/libraries/util/app_error_weak.c \
  $(SDK_ROOT)/components/libraries/strerror/nrf_strerror.c \
  $(SDK_ROOT)/modules/nrfx/drivers/src/nrfx_nvmc.c \
  $(PROJ_DIR)/main.c \
  $(PROJ_DIR)/hardware/usb_port/usb_port.c \
  $(PROJ_DIR)/hardware/clock_service/clock_service.c \
  $(PROJ_DIR)/tools/usb_terminal/usb_terminal.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/eol_detector.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/command_history.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/control_decoder.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/line_editor.c \
  $(PROJ_DIR)/hsv_picker_cli/hsv_picker_cli.c \
  $(PROJ_DIR)/tools/flash_storage/flash_storage.c \
  $(PROJ_DIR)/hsv_picker/colors_collection/colors_collection.c \
  $(PROJ_DIR)/tools/flash_storage/internal/flash_access.c \
  $(PROJ_DIR)/tools/flash_storage/internal/storage_layout.c \
  $(PROJ_DIR)/tools/flash_storage/internal/page_loader.c \
  $(PROJ_DIR)/tools/flash_storage/internal/storage_state.c \
  $(PROJ_DIR)/tools/flash_storage/internal/page_rotation.c \
  $(PROJ_DIR)/hsv_picker/hsv_picker.c \
  $(PROJ_DIR)/hsv_picker/hsv_picker_state.c \
  $(PROJ_DIR)/hsv_picker/hsv_picker_log.c \
  $(PROJ_DIR)/hardware/pwm/pwm.c \
  $(PROJ_DIR)/tools/leds/leds_pwm.c \
  $(PROJ_DIR)/hsv_picker/leds_control/leds_control.c \
  $(PROJ_DIR)/hsv_picker/leds_control/leds_control_hsv.c \
  $(PROJ_DIR)/hsv_picker/leds_control/leds_control_yellow.c \
  $(PROJ_DIR)/tools/common_utils/color.c \
  $(PROJ_DIR)/tools/common_utils/utf8_support.c \
  $(PROJ_DIR)/hardware/timer_service/timer_service.c \
  $(PROJ_DIR)/tools/btn/btn.c \
  $(PROJ_DIR)/tools/btn/btn_hw.c \
  $(PROJ_DIR)/tools/usb_logger/usb_logger.c \
  $(SDK_ROOT)/components/libraries/usbd/app_usbd.c \
  $(SDK_ROOT)/components/libraries/usbd/app_usbd_core.c \
  $(SDK_ROOT)/components/libraries/usbd/app_usbd_string_desc.c \
  $(SDK_ROOT)/components/libraries/usbd/app_usbd_serial_num.c \
  $(SDK_ROOT)/components/libraries/usbd/class/cdc/acm/app_usbd_cdc_acm.c \
  $(SDK_ROOT)/components/libraries/log/src/nrf_log_frontend.c \
  $(SDK_ROOT)/components/libraries/log/src/nrf_log_str_formatter.c \
  $(SDK_ROOT)/components/libraries/log/src/nrf_log_default_backends.c \
  $(SDK_ROOT)/components/libraries/log/src/nrf_log_backend_serial.c \
  $(SDK_ROOT)/components/libraries/log/src/nrf_log_backend_usb.c \
  $(SDK_ROOT)/components/libraries/memobj/nrf_memobj.c \
  $(SDK_ROOT)/components/libraries/balloc/nrf_balloc.c \
  $(SDK_ROOT)/external/fprintf/nrf_fprintf.c \
  $(SDK_ROOT)/external/fprintf/nrf_fprintf_format.c \
  $(SDK_ROOT)/external/utf_converter/utf.c \
  $(SDK_ROOT)/modules/nrfx/mdk/gcc_startup_nrf52840.S \
  $(SDK_ROOT)/modules/nrfx/mdk/system_nrf52840.c

# Keep the storage test build independent from application modules.
ifeq ($(ESTC_FLASH_STORAGE_POC_ENABLED),1)
SRC_FILES := $(filter-out \
  $(PROJ_DIR)/hardware/usb_port/usb_port.c \
  $(PROJ_DIR)/hardware/clock_service/clock_service.c \
  $(PROJ_DIR)/tools/usb_terminal/usb_terminal.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/eol_detector.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/command_history.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/control_decoder.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/line_editor.c \
  $(PROJ_DIR)/hsv_picker_cli/hsv_picker_cli.c \
  $(PROJ_DIR)/hsv_picker/hsv_picker.c \
  $(PROJ_DIR)/hsv_picker/hsv_picker_state.c \
  $(PROJ_DIR)/hsv_picker/colors_collection/colors_collection.c \
  $(PROJ_DIR)/tools/common_utils/utf8_support.c \
  $(PROJ_DIR)/hsv_picker/hsv_picker_log.c \
  $(PROJ_DIR)/hardware/pwm/pwm.c \
  $(PROJ_DIR)/tools/leds/leds_pwm.c \
  $(PROJ_DIR)/hsv_picker/leds_control/leds_control.c \
  $(PROJ_DIR)/hsv_picker/leds_control/leds_control_hsv.c \
  $(PROJ_DIR)/hsv_picker/leds_control/leds_control_yellow.c \
  $(PROJ_DIR)/tools/common_utils/color.c \
  $(PROJ_DIR)/hardware/timer_service/timer_service.c \
  $(PROJ_DIR)/tools/btn/btn.c \
  $(PROJ_DIR)/tools/btn/btn_hw.c, \
  $(SRC_FILES))
SRC_FILES += $(PROJ_DIR)/tools/flash_storage_test/flash_storage_test.c
endif

# Build the collection harness without application hardware modules.
ifeq ($(ESTC_COLORS_COLLECTION_TEST_ENABLED),1)
SRC_FILES := $(filter-out \
  $(PROJ_DIR)/hardware/usb_port/usb_port.c \
  $(PROJ_DIR)/hardware/clock_service/clock_service.c \
  $(PROJ_DIR)/tools/usb_terminal/usb_terminal.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/eol_detector.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/command_history.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/control_decoder.c \
  $(PROJ_DIR)/tools/usb_terminal/internal/line_editor.c \
  $(PROJ_DIR)/hsv_picker_cli/hsv_picker_cli.c \
  $(PROJ_DIR)/hsv_picker/hsv_picker.c \
  $(PROJ_DIR)/hsv_picker/hsv_picker_log.c \
  $(PROJ_DIR)/hardware/pwm/pwm.c \
  $(PROJ_DIR)/tools/leds/leds_pwm.c \
  $(PROJ_DIR)/hsv_picker/leds_control/leds_control.c \
  $(PROJ_DIR)/hsv_picker/leds_control/leds_control_hsv.c \
  $(PROJ_DIR)/hsv_picker/leds_control/leds_control_yellow.c \
  $(PROJ_DIR)/hardware/timer_service/timer_service.c \
  $(PROJ_DIR)/tools/btn/btn.c \
  $(PROJ_DIR)/tools/btn/btn_hw.c, \
  $(SRC_FILES))
SRC_FILES += $(PROJ_DIR)/tools/colors_collection_test/colors_collection_test.c
endif

ifeq ($(ESTC_FLASH_STORAGE_POC_ENABLED)$(ESTC_COLORS_COLLECTION_TEST_ENABLED),11)
$(error Enable only one standalone test mode)
endif

# Include folders common to all targets
INC_FOLDERS += \
  $(PROJ_DIR) \
  $(PROJ_DIR)/config \
  $(SDK_ROOT)/components \
  $(SDK_ROOT)/modules/nrfx/mdk \
  $(SDK_ROOT)/modules/nrfx/drivers/include/ \
  $(SDK_ROOT)/components/softdevice/mbr/headers \
  $(SDK_ROOT)/components/libraries/strerror \
  $(SDK_ROOT)/components/toolchain/cmsis/include \
  $(SDK_ROOT)/components/libraries/util \
  $(SDK_ROOT)/modules/nrfx/hal \
  $(SDK_ROOT)/modules/nrfx \
  $(SDK_ROOT)/modules/nrfx/soc \
  $(SDK_ROOT)/integration/nrfx \
  $(SDK_ROOT)/integration/nrfx/legacy \
  $(SDK_ROOT)/components/libraries/timer \
  $(SDK_ROOT)/components/libraries/delay \
  $(SDK_ROOT)/components/libraries/atomic \
  $(SDK_ROOT)/components/libraries/ringbuf \
  $(SDK_ROOT)/components/libraries/atomic_fifo \
  $(SDK_ROOT)/components/libraries/sortlist \
  $(SDK_ROOT)/components/libraries/usbd \
  $(SDK_ROOT)/components/libraries/usbd/class/cdc \
  $(SDK_ROOT)/components/libraries/usbd/class/cdc/acm \
  $(SDK_ROOT)/components/libraries/memobj \
  $(SDK_ROOT)/components/libraries/balloc \
  $(SDK_ROOT)/external/fprintf \
  $(SDK_ROOT)/external/utf_converter \
  $(SDK_ROOT)/components/libraries/experimental_section_vars \
  $(SDK_ROOT)/components/libraries/log \
  $(SDK_ROOT)/components/libraries/log/src \
  $(SDK_ROOT)/components/drivers_nrf/nrf_soc_nosd \
  $(SDK_ROOT)/components/boards

# Optimization flags
OPT = -O3 -g3
# Uncomment the line below to enable link time optimization
#OPT += -flto

# C flags common to all targets
CFLAGS += $(OPT)
CFLAGS += -DBOARD_PCA10059
CFLAGS += -DBSP_DEFINES_ONLY
CFLAGS += -DCONFIG_GPIO_AS_PINRESET
CFLAGS += -DFLOAT_ABI_HARD
CFLAGS += -DMBR_PRESENT
CFLAGS += -DNRF52840_XXAA
ifdef USB_LOGGER_ENABLED
CFLAGS += -DUSB_LOGGER_ENABLED
endif
CFLAGS += -DESTC_USB_CLI_ENABLED=$(ESTC_USB_CLI_ENABLED)
CFLAGS += -DESTC_FLASH_STORAGE_POC_ENABLED=$(ESTC_FLASH_STORAGE_POC_ENABLED)
CFLAGS += -DESTC_COLORS_COLLECTION_TEST_ENABLED=$(ESTC_COLORS_COLLECTION_TEST_ENABLED)
CFLAGS += -DUSE_APP_CONFIG
CFLAGS += -mcpu=cortex-m4
CFLAGS += -mthumb -mabi=aapcs
CFLAGS += -Wall -Werror
CFLAGS += -mfloat-abi=hard -mfpu=fpv4-sp-d16
# keep every function in a separate section, this allows linker to discard unused ones
CFLAGS += -ffunction-sections -fdata-sections -fno-strict-aliasing
CFLAGS += -fno-builtin -fshort-enums

# C++ flags common to all targets
CXXFLAGS += $(OPT)

# Assembler flags common to all targets
ASMFLAGS += -g3
ASMFLAGS += -mcpu=cortex-m4
ASMFLAGS += -mthumb -mabi=aapcs
ASMFLAGS += -mfloat-abi=hard -mfpu=fpv4-sp-d16
ASMFLAGS += -DBOARD_PCA10059
ASMFLAGS += -DBSP_DEFINES_ONLY
ASMFLAGS += -DCONFIG_GPIO_AS_PINRESET
ASMFLAGS += -DFLOAT_ABI_HARD
ASMFLAGS += -DMBR_PRESENT
ASMFLAGS += -DNRF52840_XXAA

# Linker flags
LDFLAGS += $(OPT)
LDFLAGS += -mthumb -mabi=aapcs -L$(SDK_ROOT)/modules/nrfx/mdk -T$(LINKER_SCRIPT)
LDFLAGS += -mcpu=cortex-m4
LDFLAGS += -mfloat-abi=hard -mfpu=fpv4-sp-d16
# let linker dump unused sections
LDFLAGS += -Wl,--gc-sections
# use newlib in nano version
LDFLAGS += --specs=nano.specs

nrf52840_xxaa: CFLAGS += -D__HEAP_SIZE=8192
nrf52840_xxaa: CFLAGS += -D__STACK_SIZE=8192
nrf52840_xxaa: ASMFLAGS += -D__HEAP_SIZE=8192
nrf52840_xxaa: ASMFLAGS += -D__STACK_SIZE=8192

# Add standard libraries at the very end of the linker input, after all objects
# that may need symbols provided by these libraries.
LIB_FILES += -lc -lnosys -lm


.PHONY: default help

# Default target - first one defined
default: nrf52840_xxaa

# Print all targets
help:
	@echo following targets are available:
	@echo		nrf52840_xxaa
	@echo		flash      - flashing binary

TEMPLATE_PATH := $(SDK_ROOT)/components/toolchain/gcc


include $(TEMPLATE_PATH)/Makefile.common

$(foreach target, $(TARGETS), $(call define_target, $(target)))

.PHONY: dfu

dfu_package: $(DFU_PACKAGE)

$(DFU_PACKAGE): $(OUTPUT_DIRECTORY)/nrf52840_xxaa.hex
	@echo Creating DFU package: $(DFU_PACKAGE)
	nrfutil pkg generate \
	   --hw-version 52 \
	   --application-version 1 \
	   --sd-req 0x0,0x102 \
	   --sd-id 0x102 \
	   --application $< \
	   $@

dfu: $(DFU_PACKAGE)
	@echo Performing DFU with generated package
	nrfutil dfu usb-serial -pkg $< -p $(DFU_PORT) -b 115200
