idf_component_register(
    SRCS "oxii_voice.c"
    INCLUDE_DIRS "include"
    REQUIRES 
        esp_driver_gpio 
        freertos
        esp_driver_uart
        oxii_version
) 