# AM32 firmware -- STM32C5 target (NUCLEO-C562RE now,
# STM32C532EB product later, same image by design).
# PA15 signal (AF11 USART1_TX / AF1 TIM2_CH1), PA5 LED,
# PC13 Nucleo user button (not bonded on C532EB),
# HSI reset SYSCLK 48 MHz, 64K layout (app 0x08004000,
# file name 0x0800DFE0, EEPROM 0x0800E000), SRAM 64K cap.
# Gate/comparator pins undecided: no motor outputs,
# do NOT connect motor power.
MCU := C5
PART := STM32C5
MCU_LC := $(call lc,$(MCU))
TARGETS_$(MCU) := $(call get_targets,$(MCU))
HAL_FOLDER_$(MCU) := $(HAL_FOLDER)/c5
MCU_$(MCU) := -mcpu=cortex-m33 -mthumb
LDSCRIPT_$(MCU) := $(wildcard $(HAL_FOLDER_$(MCU))/*.ld)
SRC_DIR_$(MCU) := $(HAL_FOLDER_$(MCU))/Src
CFLAGS_$(MCU) := -I$(HAL_FOLDER_$(MCU))/Inc -D$(PART)
SRC_$(MCU) := $(foreach dir,$(SRC_DIR_$(MCU)),$(wildcard $(dir)/*.[cs]))
