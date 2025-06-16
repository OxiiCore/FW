# components/oxii_ir_remote/CMakeLists.txt
idf_component_register(
    SRCS 
        "src/oxii_ir_remote.cpp"
        "arduino_compat/Arduino.cpp"
        "IRremoteESP8266/src/IRsend.cpp"
        "IRremoteESP8266/src/IRtimer.cpp"
        # Thêm các protocol cần thiết
        "IRremoteESP8266/src/ir_Samsung.cpp"
        "IRremoteESP8266/src/ir_NEC.cpp"
        "IRremoteESP8266/src/ir_LG.cpp"
        "IRremoteESP8266/src/ir_Sony.cpp"
        "IRremoteESP8266/src/ir_Panasonic.cpp"
        "IRremoteESP8266/src/ir_JVC.cpp"
        "IRremoteESP8266/src/ir_RC5_RC6.cpp"
        # AC protocols
        "IRremoteESP8266/src/ir_Fujitsu.cpp"
        "IRremoteESP8266/src/ir_Daikin.cpp"
        "IRremoteESP8266/src/ir_Mitsubishi.cpp"
        "IRremoteESP8266/src/ir_Sharp.cpp"
        "IRremoteESP8266/src/ir_Hitachi.cpp"
        "IRremoteESP8266/src/ir_Gree.cpp"
        "IRremoteESP8266/src/ir_Toshiba.cpp"
        "IRremoteESP8266/src/ir_Haier.cpp"
        "IRremoteESP8266/src/ir_Whirlpool.cpp"
        "IRremoteESP8266/src/ir_Electra.cpp"
    INCLUDE_DIRS 
        "arduino_compat"
        "include"
        "IRremoteESP8266/src"
    REQUIRES 
        driver
        esp_timer
        freertos
        esp_system
)

target_compile_definitions(${COMPONENT_LIB} PRIVATE 
    -DARDUINO=200
    -DESP32
    -DF_CPU=240000000UL
)

# C++ flags với exception support (cần cho std::string)
target_compile_options(${COMPONENT_LIB} PRIVATE 
    $<$<COMPILE_LANGUAGE:CXX>:-std=c++17>
    $<$<COMPILE_LANGUAGE:CXX>:-fexceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/arduino_compat/WString.h>
    $<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/arduino_compat/Arduino.h>
)