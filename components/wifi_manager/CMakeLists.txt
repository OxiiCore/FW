idf_component_register(
    SRCS "oxii_wifi_manager.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_wifi freertos radio_event oxii_common
)