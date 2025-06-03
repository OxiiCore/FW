#include "ir_data.h"
#include "cJSON.h"
#include <string.h>

bool oxii_ir_data_parse(const char* json_str, oxii_ir_data_t* ir_data) 
{
    if (!json_str || !ir_data) {
        return false;
    }

    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        return false;
    }

    cJSON *d = cJSON_GetObjectItem(root, "d");
    if (!d) {
        cJSON_Delete(root);
        return false;
    }

    // Parse protocol
    cJSON *protocol = cJSON_GetObjectItem(d, "Protocol");
    if (protocol && protocol->valuestring) {
        strncpy(ir_data->protocol, protocol->valuestring, sizeof(ir_data->protocol) - 1);
    }

    // Parse bits
    cJSON *bits = cJSON_GetObjectItem(d, "Bits");
    if (bits) {
        ir_data->bits = (uint8_t)bits->valueint;
    }

    // Parse commands
    cJSON *data = cJSON_GetObjectItem(d, "Data");
    if (data && data->valuestring) {
        char *data_str = strdup(data->valuestring);
        char *token = strtok(data_str, ",");
        ir_data->command_count = 0;

        while (token && ir_data->command_count < MAX_IR_COMMANDS) {
            char *slash = strchr(token, '/');
            if (slash) {
                *slash = '\0';
                uint32_t code;
                sscanf(token, "0x%lx", &code);
                ir_data->commands[ir_data->command_count].code = code;
                strncpy(ir_data->commands[ir_data->command_count].key_name, 
                       slash + 1, 
                       MAX_KEY_NAME_LEN - 1);
                ir_data->command_count++;
            }
            token = strtok(NULL, ",");
        }
        free(data_str);
    }

    // Parse repeat
    cJSON *repeat = cJSON_GetObjectItem(d, "Repeat");
    if (repeat) {
        ir_data->repeat = (uint8_t)repeat->valueint;
    }

    // Parse status
    cJSON *status = cJSON_GetObjectItem(d, "Status");
    if (status) {
        ir_data->status = (uint8_t)status->valueint;
    }

    // Parse model name
    cJSON *model = cJSON_GetObjectItem(d, "ModelName");
    if (model && model->valuestring) {
        strncpy(ir_data->model_name, model->valuestring, sizeof(ir_data->model_name) - 1);
    }

    cJSON_Delete(root);
    return true;
}
