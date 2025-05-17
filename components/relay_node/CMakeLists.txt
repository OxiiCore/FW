idf_component_register(
    SRCS "oxii_relay_node.c"
    INCLUDE_DIRS "include"
    REQUIRES
        ble_mesh_manager 
        uart_touch 
        database 
        radio_event
        rtc_time
        oxii_led
) 