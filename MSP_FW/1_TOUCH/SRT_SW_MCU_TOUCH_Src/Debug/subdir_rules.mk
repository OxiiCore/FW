################################################################################
# Automatically-generated file. Do not edit!
################################################################################

SHELL = cmd.exe

# Each subdirectory must supply rules for building sources it contributes
%.obj: ../%.c $(GEN_OPTS) | $(GEN_FILES) $(GEN_MISC_FILES)
	@echo 'Building file: "$<"'
	@echo 'Invoking: MSP430 Compiler'
	"C:/ti/ccs1200/ccs/tools/compiler/ti-cgt-msp430_21.6.0.LTS/bin/cl430" -vmspx --code_model=small --data_model=small -O3 --opt_for_speed=0 --use_hw_mpy=F5 --include_path="C:/ti/ccs1200/ccs/ccs_base/msp430/include" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/apps/powerMonitor" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/apps" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/apps/button" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/apps/control" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/apps/timer" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/apps/uartEsp" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/apps/userGpio" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/driverlib" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/driverlib/MSP430FR2xx_4xx" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/mathlib" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/captivate" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/captivate/ADVANCED" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/captivate/BASE" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/captivate/COMM" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/captivate_app" --include_path="C:/Users/itsha/OneDrive/Desktop/SHARITEK_FW/MSP_FW/1_TOUCH/SRT_SW_MCU_TOUCH_Src/captivate_config" --include_path="C:/ti/ccs1200/ccs/tools/compiler/ti-cgt-msp430_21.6.0.LTS/include" --advice:power="none" --advice:hw_config=all --define=__MSP430FR2512__ --define=TARGET_IS_MSP430FR2XX_4XX -g --gcc --printf_support=minimal --diag_warning=225 --diag_wrap=off --display_error_number --silicon_errata=CPU21 --silicon_errata=CPU22 --silicon_errata=CPU40 --preproc_with_compile --preproc_dependency="$(basename $(<F)).d_raw" $(GEN_OPTS__FLAG) "$<"
	@echo 'Finished building: "$<"'
	@echo ' '


