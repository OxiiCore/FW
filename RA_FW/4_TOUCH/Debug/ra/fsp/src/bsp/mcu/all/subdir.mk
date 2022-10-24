################################################################################
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../ra/fsp/src/bsp/mcu/all/bsp_clocks.c \
../ra/fsp/src/bsp/mcu/all/bsp_common.c \
../ra/fsp/src/bsp/mcu/all/bsp_delay.c \
../ra/fsp/src/bsp/mcu/all/bsp_group_irq.c \
../ra/fsp/src/bsp/mcu/all/bsp_guard.c \
../ra/fsp/src/bsp/mcu/all/bsp_io.c \
../ra/fsp/src/bsp/mcu/all/bsp_irq.c \
../ra/fsp/src/bsp/mcu/all/bsp_register_protection.c \
../ra/fsp/src/bsp/mcu/all/bsp_rom_registers.c \
../ra/fsp/src/bsp/mcu/all/bsp_sbrk.c \
../ra/fsp/src/bsp/mcu/all/bsp_security.c 

OBJS += \
./ra/fsp/src/bsp/mcu/all/bsp_clocks.o \
./ra/fsp/src/bsp/mcu/all/bsp_common.o \
./ra/fsp/src/bsp/mcu/all/bsp_delay.o \
./ra/fsp/src/bsp/mcu/all/bsp_group_irq.o \
./ra/fsp/src/bsp/mcu/all/bsp_guard.o \
./ra/fsp/src/bsp/mcu/all/bsp_io.o \
./ra/fsp/src/bsp/mcu/all/bsp_irq.o \
./ra/fsp/src/bsp/mcu/all/bsp_register_protection.o \
./ra/fsp/src/bsp/mcu/all/bsp_rom_registers.o \
./ra/fsp/src/bsp/mcu/all/bsp_sbrk.o \
./ra/fsp/src/bsp/mcu/all/bsp_security.o 

C_DEPS += \
./ra/fsp/src/bsp/mcu/all/bsp_clocks.d \
./ra/fsp/src/bsp/mcu/all/bsp_common.d \
./ra/fsp/src/bsp/mcu/all/bsp_delay.d \
./ra/fsp/src/bsp/mcu/all/bsp_group_irq.d \
./ra/fsp/src/bsp/mcu/all/bsp_guard.d \
./ra/fsp/src/bsp/mcu/all/bsp_io.d \
./ra/fsp/src/bsp/mcu/all/bsp_irq.d \
./ra/fsp/src/bsp/mcu/all/bsp_register_protection.d \
./ra/fsp/src/bsp/mcu/all/bsp_rom_registers.d \
./ra/fsp/src/bsp/mcu/all/bsp_sbrk.d \
./ra/fsp/src/bsp/mcu/all/bsp_security.d 


# Each subdirectory must supply rules for building sources it contributes
ra/fsp/src/bsp/mcu/all/%.o: ../ra/fsp/src/bsp/mcu/all/%.c
	@echo 'Building file: $<'
	@echo 'Invoking: GNU ARM Cross C Compiler'
	arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -O2 -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -Wunused -Wuninitialized -Wall -Wextra -Wmissing-declarations -Wconversion -Wpointer-arith -Wshadow -Wlogical-op -Waggregate-return -Wfloat-equal  -g -D_RENESAS_RA_ -DUART_LOG -DQE_TOUCH_CONFIGURATION -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src\APP\MCU_UART" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src\DRIVER" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src\APP\ESP_UART" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src\DRIVER\BUZZER" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src\softDebug" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src\SEGGER_RTT" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src\utils" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\ra\fsp\inc" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\ra\fsp\inc\api" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\ra\fsp\inc\instances" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\ra\arm\CMSIS_5\CMSIS\Core\Include" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\ra_gen" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\ra_cfg\fsp_cfg" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\ra_cfg\fsp_cfg\bsp" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src\DSpotter\include" -I"C:\Users\itsha\OneDrive\Desktop\SHARITEK_FW\RA_FW\4_TOUCH\src\Speex\include" -std=c99 -MMD -MP -MF"$(@:%.o=%.d)" -MT"$(@)" -c -o "$@" -x c "$<"
	@echo 'Finished building: $<'
	@echo ' '


