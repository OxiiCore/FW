idf_component_register(SRCS     "SRT_SW_main.cpp"
                                HW_Interface/BLE/BLE_handler.cpp 
								HW_Interface/BLE/BleControl.cpp 
								HW_Interface/BLE/esp_eddystone_api.cpp
								HW_Interface/BLE/esp_ibeacon_api.cpp
								HW_Interface/BLE_Mesh/BLE_Mesh_flash.cpp
								HW_Interface/BLE_Mesh/BLE_Mesh_handler.cpp
								HW_Interface/Flash_Driver/FlashHandler.cpp 
								HW_Interface/GPIO/OutputControl.cpp 
								HW_Interface/Wifi/Wifi_handler.cpp 
								HW_Interface/ExternalWatchDog/WatchDog.cpp 
								HW_Interface/UartVoice/UartVoice.cpp
								HW_Interface/UartVoice/voiceAuto.cpp
								HW_Interface/RMT_IR/rmtDriver.cpp
								HW_Interface/RMT_IR/IRrecord.cpp
								HW_Interface/RMT_IR/irDecode.cpp
								HW_Interface/RMT_IR/IRSender.cpp
								HW_Interface/RMT_IR/remoteControl.cpp
								HW_Interface/RMT_IR/base64.cpp
								# IRO_Handle/IRO_MCU/UART_Handler.cpp
								# IRO_Handle/IRO_MCU/IroControl.cpp
								SW_Interface/OTA/HttpHandler.cpp 
								SW_Interface/DateTime/DateTime.cpp 
								SW_Interface/DateTime/myCronJob.cpp
								SW_Interface/Mqtt/SMT_Protocol.cpp 
                                SW_Interface/Mqtt/MqttHandler.cpp 
								SW_Interface/OTA/OTA_http.cpp
								SW_Interface/OTA/BLD_mcu.cpp 
								SW_Interface/OTA/BLD_mcuVoice.cpp
								SW_Interface/Scenario/scenario.cpp
								SW_Interface/WifiConfig/gateway_config.cpp 
								SW_Interface/WifiRepeater/wifi_repeater.cpp
								Utility/HTG_Utility.cpp 
								Utility/timeCheck.cpp 
                    INCLUDE_DIRS "."
                                HW_Interface/BLE 
								HW_Interface/BLE_Mesh
								HW_Interface/GPIO
								HW_Interface/Wifi
								HW_Interface/Flash_Driver 
								HW_Interface/ExternalWatchDog
								HW_Interface/UartVoice 
								HW_Interface/RMT_IR
								# IRO_Handle/IRO_MCU
								SW_Interface/DateTime 
								SW_Interface/Mqtt 
								SW_Interface/OTA 
								SW_Interface/Scenario
								SW_Interface/WifiConfig  
								SW_Interface/WifiRepeater
								Utility)			
