idf_component_register(SRCS "app_main.c"
                    INCLUDE_DIRS "."
                    REQUIRES uart_touch database radio_event wifi_manager ble_manager rtc_time oxii_led
                    REQUIRES mqtt_manager
                    )
