# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(oxii_esp32_ble_mesh_touch_voice_idf_5_4_fw)

# Thêm cấu hình để đọc các file trong thư mục certs
target_add_binary_data(${CMAKE_PROJECT_NAME}.elf "certs/certificate.pem.crt" TEXT)
target_add_binary_data(${CMAKE_PROJECT_NAME}.elf "certs/private.pem.key" TEXT)
target_add_binary_data(${CMAKE_PROJECT_NAME}.elf "certs/mqtt_eclipse_org.pem" TEXT)
