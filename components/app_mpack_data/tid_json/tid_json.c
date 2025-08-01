#include "tid_json.h"
#include "esp_log.h"
#include "cJSON.h"


static const char *TAG = "TID_JSON";

// Nội dung data: {"tid":0,"cmd":[16,17],"addr":[184,436]}
int tid_json_get_tid_code(const char* json_str, size_t length) 
{
    char tmp[256];
    memcpy(tmp, json_str, length);
    tmp[length] = '\0';
    
    cJSON *root = cJSON_Parse(tmp);
    if (root == NULL) {
        return -1;
    }

    cJSON *tid = NULL;
    cJSON *d = cJSON_GetObjectItem(root, "d");
    
    if (d != NULL && cJSON_IsObject(d)) {
        // Trường hợp có trường "d"
        tid = cJSON_GetObjectItem(d, "tid");
    } else {
        // Trường hợp không có trường "d"
        tid = cJSON_GetObjectItem(root, "tid");
    }

    if (tid == NULL || !cJSON_IsNumber(tid)) {
        cJSON_Delete(root);
        return -1;
    }

    int tid_value = tid->valueint;
    cJSON_Delete(root);
    return tid_value;
} 

bool tid_json_parse_onoff_data(const char *data, size_t len, oxii_mqtt_mesh_tid_onoff_t *tid_data)
{
    if (!data || !tid_data || len == 0) {
        ESP_LOGW(TAG, "Dữ liệu JSON rỗng hoặc tham số không hợp lệ");
        return false;
    }

    char json_str[1024] = {0};  // Tăng buffer size để chứa 100 nodes
    size_t copy_len = len < sizeof(json_str) - 1 ? len : sizeof(json_str) - 1;
    memcpy(json_str, data, copy_len);
    json_str[copy_len] = '\0';

    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ JSON parse failed");
        return false;
    }

    cJSON *d_obj = cJSON_GetObjectItem(root, "d");
    cJSON *target_obj = NULL;
    
    if (d_obj != NULL && cJSON_IsObject(d_obj)) {
        // Trường hợp có trường "d"
        target_obj = d_obj;
    } else {
        // Trường hợp không có trường "d"
        target_obj = root;
    }

    // Parse TID
    cJSON *tid_obj = cJSON_GetObjectItem(target_obj, "tid");
    if (!tid_obj || !cJSON_IsNumber(tid_obj)) {
        ESP_LOGW(TAG, "⚠️ Không có 'tid' hoặc không phải số");
        cJSON_Delete(root);
        return false;
    }
    tid_data->tid = (uint8_t)tid_obj->valueint;

    // Parse danh sách địa chỉ
    cJSON *adr_array = cJSON_GetObjectItem(target_obj, "adr");
    if (!adr_array || !cJSON_IsArray(adr_array)) {
        ESP_LOGW(TAG, "⚠️ Không có 'adr' hoặc không phải mảng");
        cJSON_Delete(root);
        return false;
    }

    int adr_size = cJSON_GetArraySize(adr_array);
    if (adr_size > 100) { 
        ESP_LOGW(TAG, "⚠️ Số lượng phần tử địa chỉ vượt quá giới hạn (max 100)");
        cJSON_Delete(root);
        return false;
    }

    tid_data->count = adr_size;

    // Parse từng địa chỉ
    for (int i = 0; i < tid_data->count; i++) {
        tid_data->addr[i] = cJSON_GetArrayItem(adr_array, i)->valueint;
    }

    // Parse danh sách lệnh
    cJSON *cmd_array = cJSON_GetObjectItem(target_obj, "cmd");
    if (!cmd_array || !cJSON_IsArray(cmd_array)) {
        ESP_LOGW(TAG, "⚠️ Không có 'cmd' hoặc không phải mảng");
        cJSON_Delete(root);
        return false;
    }

    int cmd_size = cJSON_GetArraySize(cmd_array);
    if (cmd_size != tid_data->count) {
        ESP_LOGW(TAG, "⚠️ Số lượng lệnh không khớp với số lượng địa chỉ");
        cJSON_Delete(root);
        return false;
    }

    // Parse từng lệnh
    for (int i = 0; i < cmd_size; i++) {
        tid_data->cmd[i] = cJSON_GetArrayItem(cmd_array, i)->valueint;
    }

    cJSON_Delete(root);
    return true;
}

bool oxii_parse_json_mesh_tid_setting_data(const char *data, size_t len, 
                                            oxii_mqtt_mesh_tid_setting_t *tid_data)
{
    if (!data || !tid_data || len == 0) {
        ESP_LOGW(TAG, "Dữ liệu JSON rỗng hoặc tham số không hợp lệ");
        return false;
    }

    char json_str[1024] = {0};  // Tăng buffer size để chứa 100 nodes
    size_t copy_len = len < sizeof(json_str) - 1 ? len : sizeof(json_str) - 1;
    memcpy(json_str, data, copy_len);
    json_str[copy_len] = '\0';

    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ JSON parse failed");
        return false;
    }

    cJSON *d_obj = cJSON_GetObjectItem(root, "d");
    cJSON *target_obj = NULL;
    
    if (d_obj != NULL && cJSON_IsObject(d_obj)) {
        // Trường hợp có trường "d"
        target_obj = d_obj;
    } else {
        // Trường hợp không có trường "d"
        target_obj = root;
    }

    // Parse TID
    cJSON *tid_obj = cJSON_GetObjectItem(target_obj, "tid");
    if (!tid_obj || !cJSON_IsNumber(tid_obj)) {
        ESP_LOGW(TAG, "⚠️ Không có 'tid' hoặc không phải số");
        cJSON_Delete(root);
        return false;
    }
    tid_data->tid = (uint8_t)tid_obj->valueint;

    // Parse địa chỉ
    cJSON *adr_obj = cJSON_GetObjectItem(target_obj, "adr");
    if (adr_obj && (cJSON_IsString(adr_obj) || cJSON_IsNumber(adr_obj))) {
        int adr_value = cJSON_IsString(adr_obj) ? atoi(adr_obj->valuestring) : adr_obj->valueint;
        tid_data->addr = (uint16_t)adr_value;
    } else {
        ESP_LOGW(TAG, "⚠️ Không có 'adr' hoặc không phải số/chuỗi");
        cJSON_Delete(root);
        return false;
    }

    // Parse cmd - có thể là mảng hoặc object
    cJSON *cmd_obj = cJSON_GetObjectItem(target_obj, "cmd");
    if (!cmd_obj) {
        ESP_LOGW(TAG, "⚠️ Không có trường 'cmd'");
        cJSON *level_obj = cJSON_GetObjectItem(target_obj, "level");
        if (level_obj && cJSON_IsNumber(level_obj)) {
            tid_data->cmd[0] = (uint8_t)level_obj->valueint;
            tid_data->cmd_length = 1;
            cJSON_Delete(root);
            return true;
        } else {
            ESP_LOGW(TAG, "⚠️ Không có trường 'level' hoặc không phải số");
            cJSON_Delete(root);
            return false;
        }
    }
    

    if (cJSON_IsArray(cmd_obj)) {
        // Định dạng cũ - cmd là mảng số
        int cmd_count = cJSON_GetArraySize(cmd_obj);
        if (cmd_count > 200) cmd_count = 200; // Giới hạn số lệnh (giữ nguyên vì cmd có thể dài)
        tid_data->cmd_length = cmd_count;

        for (int i = 0; i < cmd_count; i++) {
            cJSON *cmd_item = cJSON_GetArrayItem(cmd_obj, i);
            if (!cmd_item || !cJSON_IsNumber(cmd_item)) {
                ESP_LOGW(TAG, "⚠️ Lệnh cmd[%d] không hợp lệ", i);
                cJSON_Delete(root);
                return false;
            }
            tid_data->cmd[i] = (uint8_t)cmd_item->valueint;
        }
    } else if (cJSON_IsObject(cmd_obj)) {
        // Định dạng mới - cmd là object JSON, lưu thành chuỗi
        char *cmd_json_str = cJSON_Print(cmd_obj);
        if (!cmd_json_str) {
            ESP_LOGW(TAG, "⚠️ Không thể chuyển cmd object thành chuỗi");
            cJSON_Delete(root);
            return false;
        }
        
        // Copy chuỗi JSON vào buffer cmd
        size_t json_len = strlen(cmd_json_str);
        if (json_len >= sizeof(tid_data->cmd)) {
            ESP_LOGW(TAG, "⚠️ Chuỗi JSON quá dài (%zu bytes)", json_len);
            free(cmd_json_str);
            cJSON_Delete(root);
            return false;
        }
        
        strcpy(tid_data->cmd, cmd_json_str);
        tid_data->cmd_length = json_len;
        
        free(cmd_json_str);
    } else {
        ESP_LOGW(TAG, "⚠️ Trường 'cmd' không phải mảng hoặc object");
        cJSON_Delete(root);
        return false;
    }

    cJSON_Delete(root);
    return true;
}
//  DATA: {"d":{"adr":"4649","wifi_wakeUp":1}}
bool oxii_parse_json_mesh_wifi_wakeup_data(const char *data, size_t len, 
                                            oxii_mqtt_mesh_wifi_wakeup_t *wifi_wakeup_data)
{
    if (!data || !wifi_wakeup_data || len == 0) {
        ESP_LOGW(TAG, "Dữ liệu JSON rỗng hoặc tham số không hợp lệ");
        return false;
    }

    char json_str[1024] = {0};  // Tăng buffer size để chứa 100 nodes
    size_t copy_len = len < sizeof(json_str) - 1 ? len : sizeof(json_str) - 1;
    memcpy(json_str, data, copy_len);
    json_str[copy_len] = '\0';

    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ JSON parse failed");  
        return false;
    }

    cJSON *d_obj = cJSON_GetObjectItem(root, "d");
    cJSON *target_obj = NULL;
    
    if (d_obj != NULL && cJSON_IsObject(d_obj)) {
        // Trường hợp có trường "d" 
        target_obj = d_obj;
    } else {
        // Trường hợp không có trường "d"
        target_obj = root;
    }

    // Parse địa chỉ
    cJSON *adr_obj = cJSON_GetObjectItem(target_obj, "adr");
    if (adr_obj && (cJSON_IsString(adr_obj) || cJSON_IsNumber(adr_obj))) {
        int adr_value = cJSON_IsString(adr_obj) ? atoi(adr_obj->valuestring) : adr_obj->valueint;
        wifi_wakeup_data->addr = (uint16_t)adr_value;
    } else {
        ESP_LOGW(TAG, "⚠️ Không có 'adr' hoặc không phải số");
        cJSON_Delete(root);
        return false;
    }

    // Parse wifi_wakeup
    cJSON *wifi_wakeup_obj = cJSON_GetObjectItem(target_obj, "wifi_wakeUp");
    if (wifi_wakeup_obj && cJSON_IsNumber(wifi_wakeup_obj)) {
        wifi_wakeup_data->wifi_wakeup = (uint8_t)wifi_wakeup_obj->valueint;
    } else {
        ESP_LOGW(TAG, "⚠️ Không có 'wifi_wakeUp' hoặc không phải số");
        cJSON_Delete(root);
        return false;
    }

    cJSON_Delete(root);
    return true;
}

// Nội dung data: {"d":{"adr":5133,"property":"bleMesh_configGroup","info":{"act":1,"lid":[1],"group":49152}}}
bool oxii_parse_json_mesh_info_data(const char *data, size_t len, 
                                    oxii_mqtt_mesh_info_t *mesh_info_data)
{
    if (!data || !mesh_info_data || len == 0) {
        ESP_LOGW(TAG, "Dữ liệu JSON rỗng hoặc tham số không hợp lệ");
        return false;
    }

    char json_str[1024] = {0};  // Tăng buffer size để chứa 100 nodes
    size_t copy_len = len < sizeof(json_str) - 1 ? len : sizeof(json_str) - 1;
    memcpy(json_str, data, copy_len);
    json_str[copy_len] = '\0';

    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ JSON parse failed");
        return false;
    }   

    cJSON *d_obj = cJSON_GetObjectItem(root, "d");
    cJSON *target_obj = NULL;
    
    if (d_obj != NULL && cJSON_IsObject(d_obj)) {
        // Trường hợp có trường "d" 
        target_obj = d_obj;
    } else {    
        // Trường hợp không có trường "d"
        target_obj = root;
    }

    // Parse địa chỉ
    cJSON *adr_obj = cJSON_GetObjectItem(target_obj, "adr");
    if (adr_obj && cJSON_IsNumber(adr_obj)) {
        mesh_info_data->addr = (uint16_t)adr_obj->valueint; 
    } else {
        ESP_LOGW(TAG, "⚠️ Không có 'adr' hoặc không phải số");
        cJSON_Delete(root);
        return false;
    }

    // Parse property
    cJSON *property_obj = cJSON_GetObjectItem(target_obj, "property");
    if (property_obj && cJSON_IsString(property_obj)) {
        strncpy(mesh_info_data->property, property_obj->valuestring, sizeof(mesh_info_data->property)-1);
    }

    // Parse info
    cJSON *info_obj = cJSON_GetObjectItem(target_obj, "info");
    if (info_obj && cJSON_IsObject(info_obj)) {
        if (strcmp(mesh_info_data->property, "bleMesh_configGroup") == 0) {
            // Parse act
            cJSON *act_obj = cJSON_GetObjectItem(info_obj, "act");
            if (act_obj && cJSON_IsNumber(act_obj)) {
                mesh_info_data->act = (uint8_t)act_obj->valueint;
            } else {
                ESP_LOGW(TAG, "⚠️ Không có 'act' hoặc không phải số");
                cJSON_Delete(root);
                return false;
            }
            // Parse lid
            cJSON *lid_obj = cJSON_GetObjectItem(info_obj, "lid");
            if (lid_obj && cJSON_IsArray(lid_obj)) {
                int lid_count = cJSON_GetArraySize(lid_obj);
                for (int i = 0; i < lid_count; i++) {
                    mesh_info_data->lid[i] = cJSON_GetArrayItem(lid_obj, i)->valueint;
                }
            }
            // Parse group
            cJSON *group_obj = cJSON_GetObjectItem(info_obj, "group");
            if (group_obj && cJSON_IsNumber(group_obj)) {
                mesh_info_data->group = (uint16_t)group_obj->valueint;
            } else {
                ESP_LOGW(TAG, "⚠️ Không có 'group' hoặc không phải số");
                cJSON_Delete(root);
                return false;
            }
        } else if (strcmp(mesh_info_data->property, "group_bleMesh") == 0) {
            // Parse t, u, v
            cJSON *t_obj = cJSON_GetObjectItem(info_obj, "t");
            cJSON *u_obj = cJSON_GetObjectItem(info_obj, "u");
            cJSON *v_obj = cJSON_GetObjectItem(info_obj, "v");
            mesh_info_data->t = (t_obj && cJSON_IsNumber(t_obj)) ? (uint8_t)t_obj->valueint : 0;
            mesh_info_data->u = (u_obj && cJSON_IsNumber(u_obj)) ? (uint16_t)u_obj->valueint : 0;
            mesh_info_data->v = (v_obj && cJSON_IsNumber(v_obj)) ? (uint8_t)v_obj->valueint : 0;
        }
        else if (strcmp(mesh_info_data->property, "bleMesh_connectMulti") == 0) {
            // Parse act
            cJSON *act_obj = cJSON_GetObjectItem(info_obj, "act");
            if (act_obj && cJSON_IsNumber(act_obj)) {
                mesh_info_data->act = (uint8_t)act_obj->valueint;
            } else {
                ESP_LOGW(TAG, "⚠️ Không có 'act' hoặc không phải số");
                cJSON_Delete(root);
                return false;
            }
            // Parse id
            cJSON *id_obj = cJSON_GetObjectItem(info_obj, "id");
            if (id_obj && cJSON_IsNumber(id_obj)) {
                mesh_info_data->lid[0] = (uint8_t)id_obj->valueint;
            } else {
                ESP_LOGW(TAG, "⚠️ Không có 'id' hoặc không phải số");
                cJSON_Delete(root);
                return false;
            }
            // Parse key
            cJSON *key_obj = cJSON_GetObjectItem(info_obj, "key");
            if (key_obj && cJSON_IsNumber(key_obj)) {
                mesh_info_data->group = (uint16_t)key_obj->valueint;
            } else {
                ESP_LOGW(TAG, "⚠️ Không có 'key' hoặc không phải số");
                cJSON_Delete(root);
                return false;
            }
        }
    }

    cJSON_Delete(root);
    return true;
}
