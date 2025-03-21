# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

# set(CONF_FILE prj.conf overlay-${BOARD}.conf)
# set(CONF_FILE ${CONF_FILE} CONFIG_IDLE_STACK_SIZE 4096)  # Thêm dòng này

macro(app_set_runner_args)
  board_runner_args(dfu-util "--dfuse-modifiers=force:mass-erase")
  board_runner_args(pyocd "--erase")
  board_runner_args(nrfjprog "--erase")
endmacro()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(nvs)


set(common_dir ${CMAKE_CURRENT_SOURCE_DIR}/../common/src)

target_sources(app PRIVATE
    src/main.c
    src/52840_nvs.c
    src/52840_mesh.c
    src/52840_ble.c  
      src/52840_timer.c
    src/dfu_dist.c
    src/52840_SMT_Protocol.c
    ${NRF_DIR}/samples/bluetooth/mesh/common/smp_bt.c
    ${common_dir}/dfu_target.c
    # C:/ncs/v2.4.1/modules/lib/cjson/CJSON.c
)

target_include_directories(app PRIVATE
    ${ZEPHYR_BASE}/subsys/fs/nvs
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${ZEPHYR_BASE}/include/zephyr/portability
    ${common_dir}
    ${NRF_DIR}/samples/bluetooth/mesh/common
    # C:/ncs/v2.4.1/modules/lib/cjson
)
