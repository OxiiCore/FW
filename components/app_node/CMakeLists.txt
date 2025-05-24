idf_component_register(
    SRCS "oxii_app_node.c"
    INCLUDE_DIRS "include"
    REQUIRES
        freertos
        ble_mesh_manager 
        database 
        rtc_time
        oxii_common
        mpack
        oxii_version
        oxii_button_led
) 