idf_component_register(
    SRCS "oxii_gateway_node.c"
    INCLUDE_DIRS "include"
    REQUIRES 
        mqtt_manager 
        ble_mesh_manager 
        wifi_manager 
        uart_touch 
        database 
        radio_event
        rtc_time
        oxii_led
) 