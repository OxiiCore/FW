# components/oxii_ir_remote/CMakeLists.txt
idf_component_register(
    SRCS 
        "src/oxii_ir_remote.cpp"
        "src/ir_ac_bridge.cpp"
        "arduino_compat/Arduino.cpp"
        "IRremoteESP8266/src/IRsend.cpp"
        "IRremoteESP8266/src/IRtimer.cpp"
        "IRremoteESP8266/src/IRutils.cpp"
        "IRremoteESP8266/src/IRtext.cpp"
        "IRremoteESP8266/src/IRac.cpp"
        # Thêm các protocol cần thiết
        "IRremoteESP8266/src/ir_Samsung.cpp"
        "IRremoteESP8266/src/ir_NEC.cpp"
        "IRremoteESP8266/src/ir_LG.cpp"
        "IRremoteESP8266/src/ir_Sony.cpp"
        "IRremoteESP8266/src/ir_Panasonic.cpp"
        "IRremoteESP8266/src/ir_Carrier.cpp"
        "IRremoteESP8266/src/ir_JVC.cpp"
        "IRremoteESP8266/src/ir_RC5_RC6.cpp"
        "IRremoteESP8266/src/ir_Coolix.cpp"
        "IRremoteESP8266/src/ir_Corona.cpp"
        "IRremoteESP8266/src/ir_Ecoclim.cpp"
        "IRremoteESP8266/src/ir_Goodweather.cpp"
        # AC protocols
        "IRremoteESP8266/src/ir_Electra.cpp"
        "IRremoteESP8266/src/ir_Airton.cpp"
        "IRremoteESP8266/src/ir_Airwell.cpp"
        "IRremoteESP8266/src/ir_Amcor.cpp"
        "IRremoteESP8266/src/ir_Argo.cpp"
        "IRremoteESP8266/src/ir_Bosch.cpp"
        "IRremoteESP8266/src/ir_Delonghi.cpp"
        "IRremoteESP8266/src/ir_Fujitsu.cpp"
        "IRremoteESP8266/src/ir_Daikin.cpp"
        "IRremoteESP8266/src/ir_Mitsubishi.cpp"
        "IRremoteESP8266/src/ir_MitsubishiHeavy.cpp"
        "IRremoteESP8266/src/ir_Midea.cpp"
        "IRremoteESP8266/src/ir_Mirage.cpp"
        "IRremoteESP8266/src/ir_Neoclima.cpp"
        "IRremoteESP8266/src/ir_Sharp.cpp"
        "IRremoteESP8266/src/ir_Sanyo.cpp"
        "IRremoteESP8266/src/ir_Tcl.cpp"
        "IRremoteESP8266/src/ir_Technibel.cpp"
        "IRremoteESP8266/src/ir_Teco.cpp"
        "IRremoteESP8266/src/ir_Trotec.cpp"
        "IRremoteESP8266/src/ir_Truma.cpp"
        "IRremoteESP8266/src/ir_Vestel.cpp"
        "IRremoteESP8266/src/ir_Voltas.cpp"
        "IRremoteESP8266/src/ir_Kelvinator.cpp"
        "IRremoteESP8266/src/ir_Rhoss.cpp"
        "IRremoteESP8266/src/ir_York.cpp"
        "IRremoteESP8266/src/ir_Kelon.cpp"
        # Giữ tối thiểu các hãng bạn cần: Samsung, LG, Panasonic, Sharp, Toshiba, Daikin, Electra
        "IRremoteESP8266/src/ir_Hitachi.cpp"
        "IRremoteESP8266/src/ir_Gree.cpp"
        "IRremoteESP8266/src/ir_Toshiba.cpp"
        "IRremoteESP8266/src/ir_Haier.cpp"
        "IRremoteESP8266/src/ir_Whirlpool.cpp"
        "IRremoteESP8266/src/ir_Transcold.cpp"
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
    -DOXII_ENABLE_IRAC=1
    # Giảm undefined reference: tắt mặc định, chỉ bật protocol cần dùng
    -D_IR_ENABLE_DEFAULT_=false
    -DSEND_RAW=true
    -DSEND_NEC=true
    -DSEND_SAMSUNG=true
    -DSEND_LG=true
    -DSEND_SONY=true
    -DSEND_PANASONIC=true
    -DSEND_JVC=true
    -DSEND_RC5=true
    -DSEND_RC6=true
    -DSEND_SHARP=true
    -DSEND_TOSHIBA=true
    # AC vendors theo yêu cầu
    -DSEND_DAIKIN=true
    -DSEND_SAMSUNG_AC=true
    -DSEND_PANASONIC_AC=true
    -DSEND_SHARP_AC=true
    -DSEND_TOSHIBA_AC=true
    -DSEND_ELECTRA_AC=true
    -DSEND_MITSUBISHI_AC=true
    -DSEND_FUJITSU_AC=true
    -DSEND_SANYO_AC=true
    -DSEND_TCL96AC=true
    # Bật MIDEA để IRac switch có case MIDEA hoạt động
    -DSEND_MIDEA=true
    -DSEND_MIDEA24=true
)

# C++ flags với exception support (cần cho std::string)
target_compile_options(${COMPONENT_LIB} PRIVATE 
    $<$<COMPILE_LANGUAGE:CXX>:-std=c++17>
    $<$<COMPILE_LANGUAGE:CXX>:-fexceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/arduino_compat/WString.h>
    $<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/arduino_compat/Arduino.h>
)