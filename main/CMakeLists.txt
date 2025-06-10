idf_component_register(SRCS "app_main.c"
                    INCLUDE_DIRS "."
                    REQUIRES
                        freertos
                        esp_system
                        esp_coex
                        esp-tls
                        database 
                        radio_event 
                        wifi_manager 
                        rtc_time 
                        oxii_button_led
                        oxii_common
                        ble_manager
                        mqtt_manager
                        ble_mesh_manager
                        app_node
                        app_gateway
                        oxii_version
                        oxii_voice
                    )

