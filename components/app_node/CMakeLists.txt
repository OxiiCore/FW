idf_component_register(
    SRCS "oxii_app_node.c"
    INCLUDE_DIRS "include"
    REQUIRES
        freertos
        ble_mesh_manager 
        database 
        rtc_time
        oxii_common
        app_mpack_data
        oxii_version
        oxii_button_led
) 