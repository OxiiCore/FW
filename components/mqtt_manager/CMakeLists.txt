idf_component_register(
    SRCS "mqtt_parse_data.c" "oxii_mqtt_manager.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_common mqtt mbedtls json
) 