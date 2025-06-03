#ifndef _IR_DATA_H_
#define _IR_DATA_H_

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#define MAX_IR_COMMANDS 32
#define MAX_KEY_NAME_LEN 16

typedef struct {
    char protocol[16];
    uint8_t bits;
    struct {
        uint32_t code;
        char key_name[MAX_KEY_NAME_LEN];
    } commands[MAX_IR_COMMANDS];
    uint8_t command_count;
    uint8_t repeat;
    uint8_t status;
    char model_name[32];
} oxii_ir_data_t;

/**
 * @brief Parse JSON string to oxii_ir_data_t struct
 * 
 * @param json_str Input JSON string
 * @param ir_data Output struct to store parsed data
 * @return true if parse successful
 * @return false if parse failed
 */
bool oxii_ir_data_parse(const char* json_str, oxii_ir_data_t* ir_data);

#endif /* _IR_DATA_H_ */
