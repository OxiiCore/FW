#include "esp_err.h"
#include <string.h>

extern "C" {
#include "oxii_ir_remote.h"
}

#include "IRac.h"
#include "IRremoteESP8266.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#define TAG "IRacBridge"

extern "C" esp_err_t oxii_ir_ac_send_std(const oxii_ir_ac_cmd_t* cmd) {
    ESP_LOGI(TAG, "🔴 Sending AC command...");

    if (!cmd) return ESP_ERR_INVALID_ARG;
    // use_modulation = true để phát sóng mang 38kHz
    // Dùng static để giữ previous state (_prev) giữa các lần gửi, giúp một số hãng xử lý Power chính xác hơn
    static IRac ac((uint16_t)OXII_IR_SEND_PIN, false, true);

    decode_type_t proto = decode_type_t::UNKNOWN;
    // Chuẩn hóa theo prefix để tránh lệch chuỗi vendor giữa MQTT và VOICE
    if (!strncasecmp(cmd->vendor, "DAIKIN", 6) || !strncasecmp(cmd->vendor, "DAIKIN128", 10) || !strncasecmp(cmd->vendor, "DAIKIN176", 11)) proto = decode_type_t::DAIKIN;
    else if (!strncasecmp(cmd->vendor, "SAMSUNG", 7) || !strncasecmp(cmd->vendor, "SAMSUNG_AC", 10)) proto = decode_type_t::SAMSUNG_AC;
    else if (!strncasecmp(cmd->vendor, "LG", 2) || !strncasecmp(cmd->vendor, "LG_AC", 5)) proto = decode_type_t::LG;
    else if (!strncasecmp(cmd->vendor, "PANASONIC", 9) || !strncasecmp(cmd->vendor, "PANASONIC_AC", 12)) proto = decode_type_t::PANASONIC_AC;
    else if (!strncasecmp(cmd->vendor, "SHARP", 5) || !strncasecmp(cmd->vendor, "SHARP_AC", 8)) proto = decode_type_t::SHARP_AC;
    else if (!strncasecmp(cmd->vendor, "TOSHIBA", 7) || !strncasecmp(cmd->vendor, "TOSHIBA_AC", 10)) proto = decode_type_t::TOSHIBA_AC;
    else if (!strncasecmp(cmd->vendor, "ELECTRA", 7) || !strncasecmp(cmd->vendor, "ELECTRA_AC", 10)) proto = decode_type_t::ELECTRA_AC;
    else if (!strncasecmp(cmd->vendor, "MIDEA", 5) || !strncasecmp(cmd->vendor, "MIDEA24", 7)) proto = decode_type_t::MIDEA;
    else if (!strncasecmp(cmd->vendor, "MITSUBISHI", 10) || !strncasecmp(cmd->vendor, "MITSUBISHI_AC", 13)) proto = decode_type_t::MITSUBISHI_AC;
    else if (!strncasecmp(cmd->vendor, "HITACHI", 7) || !strncasecmp(cmd->vendor, "HITACHI_AC", 10)) proto = decode_type_t::HITACHI_AC;
    else if (!strncasecmp(cmd->vendor, "FUJITSU", 7) || !strncasecmp(cmd->vendor, "FUJITSU_AC", 10)) proto = decode_type_t::FUJITSU_AC;
    else if (!strncasecmp(cmd->vendor, "TCL", 3) || !strncasecmp(cmd->vendor, "TCL96AC", 7)) proto = decode_type_t::TCL96AC;
    else if (!strncasecmp(cmd->vendor, "SANYO", 5) || !strncasecmp(cmd->vendor, "SANYO_AC", 8)) proto = decode_type_t::SANYO_AC;

    if (proto == decode_type_t::UNKNOWN) return ESP_ERR_NOT_SUPPORTED;

    ac.next.protocol = proto;
    ac.next.power = (strcasecmp(cmd->power, "On") == 0);
    ESP_LOGI(TAG, "🔴 ac.next.protocol = %d", (int)proto);
    ESP_LOGI(TAG, "🔴 ac.next.power = %d", (int)ac.next.power);

    if (!strcasecmp(cmd->mode, "Cool")) ac.next.mode = stdAc::opmode_t::kCool;
    else if (!strcasecmp(cmd->mode, "Heat")) ac.next.mode = stdAc::opmode_t::kHeat;
    else if (!strcasecmp(cmd->mode, "Dry")) ac.next.mode = stdAc::opmode_t::kDry;
    else if (!strcasecmp(cmd->mode, "Fan")) ac.next.mode = stdAc::opmode_t::kFan;
    else ac.next.mode = stdAc::opmode_t::kAuto;

    ESP_LOGI(TAG, "🔴 ac.next.mode = %d", (int)ac.next.mode);

    int temp = 24;
    if (strlen(cmd->temp) > 0) temp = atoi(cmd->temp);
    if (temp < 16) temp = 16; else if (temp > 30) temp = 30;
    ESP_LOGI(TAG, "🔴 ac.next.degrees = %d", (int)temp);

    ac.next.degrees = temp;
    ac.next.celsius = true;

    if (!strcasecmp(cmd->fan_speed, "Low")) ac.next.fanspeed = stdAc::fanspeed_t::kMin;
    else if (!strcasecmp(cmd->fan_speed, "Medium")) ac.next.fanspeed = stdAc::fanspeed_t::kMedium;
    else if (!strcasecmp(cmd->fan_speed, "High")) ac.next.fanspeed = stdAc::fanspeed_t::kMax;
    else ac.next.fanspeed = stdAc::fanspeed_t::kAuto;

    ESP_LOGI(TAG, "🔴 ac.next.fanspeed = %d", (int)ac.next.fanspeed);

    ac.next.swingv = (!strcasecmp(cmd->swing_v, "On")) ? stdAc::swingv_t::kAuto : stdAc::swingv_t::kOff;
    ac.next.swingh = (!strcasecmp(cmd->swing_h, "On")) ? stdAc::swingh_t::kAuto : stdAc::swingh_t::kOff;

    bool ok = ac.sendAc();
    if (!ok) {
        ESP_LOGE(TAG, "ac.sendAc() returned false");
        return ESP_FAIL;
    }
    return ESP_OK;
}


