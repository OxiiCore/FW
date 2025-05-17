idf_component_register(SRCS "app_main.c"
                    INCLUDE_DIRS "."
                    REQUIRES
                        oxii_common
                        esp_system
                        uart_touch 
                        database 
                        radio_event 
                        wifi_manager 
                        rtc_time 
                        oxii_led
                        ble_manager
                        mqtt_manager
                        ble_mesh_manager
                        gateway_node
                        relay_node
                    )
