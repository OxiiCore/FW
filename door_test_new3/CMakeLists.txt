# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(door_test)

target_sources(app PRIVATE src/main.c
                            src/i2c_sw_door.c
                            src/led.c
                            src/Drivers/User/et6034a_soft_i2c.c
                            src/Drivers/User/timebase.c
                            src/Drivers/User/nvs_data.c
                            src/Drivers/User/uart_dri.c
                            src/Drivers/User/fingerprint_dri.c
                            
                            src/App/mainfunctionlist_app.c
                            src/App/led_app.c
                            src/App/motor_app.c
                            src/App/user_app.c
                            src/App/finger_print.c
                            
                            src/Mid/keypad.c
                            src/Mid/motor.c
                            src/Mid/fingerprint.c
                            src/Mid/audio.c

                            src/Global/sum.c
                            src/Global/global_fn.c
                            src/Global/Queue.c
                            src/Global/timer_count.c

                )

target_include_directories(app PRIVATE
    ${ZEPHYR_BASE}/subsys/fs/nvs
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${ZEPHYR_BASE}/include/zephyr/portability
    ${common_dir}
    ${NRF_DIR}/samples/bluetooth/mesh/common
)






# # SPDX-License-Identifier: Apache-2.0

# cmake_minimum_required(VERSION 3.20.0)

# # set(CONF_FILE prj.conf overlay-${BOARD}.conf)
# # set(CONF_FILE ${CONF_FILE} CONFIG_IDLE_STACK_SIZE 4096)  # Thêm dòng này

# macro(app_set_runner_args)
#   board_runner_args(dfu-util "--dfuse-modifiers=force:mass-erase")
#   board_runner_args(pyocd "--erase")
#   board_runner_args(nrfjprog "--erase")
# endmacro()

# find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
# project(nvs)


# set(common_dir ${CMAKE_CURRENT_SOURCE_DIR}/../common/src)

# target_sources(app PRIVATE
#     src/main.c
#     src/52840_nvs.c
#     src/52840_mesh.c
#     src/52840_ble.c  
#     src/52840_timer.c
#     src/52840_test.c
#     # src/52840_json.c
#     src/ultis_oxii.c
#     src/52840_SMT_Protocol.c
#     src/dfu_dist.c
#     src/cts.c
#     src/52840_uart.c
#     ${NRF_DIR}/samples/bluetooth/mesh/common/smp_bt.c
#     ${common_dir}/dfu_target.c
# )

# target_include_directories(app PRIVATE
#     ${ZEPHYR_BASE}/subsys/fs/nvs
#     ${CMAKE_CURRENT_SOURCE_DIR}/include
#     ${ZEPHYR_BASE}/include/zephyr/portability
#     ${common_dir}
#     ${NRF_DIR}/samples/bluetooth/mesh/common
# )

