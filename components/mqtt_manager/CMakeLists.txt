idf_component_register(
    SRCS "oxii_mqtt_manager.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_common mqtt mbedtls json
) 