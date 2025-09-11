#ifndef __ULTIS_OXII_H__
#define __ULTIS_OXII_H__

#include <stddef.h>
#include <stdio.h>
#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/device.h>
#include <string.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/fs/nvs.h>

#define OXII_GET_BIT(val, bit)           ((val>>bit) & 0x01)
#define OXII_SET_BIT(val, bit)           (val |= (0x01<<bit))
#define OXII_CLEAR_BIT(val, bit)         (val &= ~(0x01<<bit))
#define OXII_TOGGLE_BIT(val, bit)        (val ^= (0x01<<bit))


uint8_t updateStatus(uint8_t bt1, uint8_t bt2, uint8_t bt3,uint8_t number_bt);
bool has_led_state_changed(int led_1, int led_2, int led_3);
void check_led_state_and_send_data(uint8_t seconds_count, uint16_t adrr_gw);
uint8_t check_state_mode(uint8_t level);
void printk_label();
void handle_timing_logic_ble_to_mesh(void);
void handle_timing_logic(uint8_t count_tesst);
void check_button_state(uint8_t count_tesst);
void check_button_change(uint8_t count_tesst_b);
void save_old_fw_version();
void perform_ota_update() ;

uint8_t BLE_Mesh_setGroup(uint8_t list_id, uint16_t group);
uint8_t BLE_Mesh_editGroup(uint8_t list_id, uint16_t group);
void Touch_setStateGroup(uint16_t group, uint8_t value);
void BLE_Mesh_logInfoGroup();
void BLE_Mesh_reportInfoGroupViaBleMesh(uint8_t *info);
void configure_group(uint8_t lid_val, uint16_t Addr_group, uint8_t Group_L, uint8_t Group_H, uint8_t adrr_gw);
void edit_group(uint8_t lid_val, uint16_t Addr_group, uint8_t Group_L, uint8_t Group_H, uint8_t adrr_gw, uint8_t* data_config);

#endif /* __ULTIS_OXII_H__ */
