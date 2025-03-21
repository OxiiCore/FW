#ifndef _USER_APP_H_
#define _USER_APP_H_

#ifdef __cplusplus
extern "C" {
#endif


#include "door.h"

#define MAX_INPUT_PASS_LENGTH 5 // Độ dài mật khẩu
void check_password(uint8_t passs);
void create_task_FN_2_Task_Manager(void);
void FINGERPRINT_SaveFingerPrint(uint16_t ID);
void save_password(uint8_t passs_new, uint8_t ID);
void check_password_admin_user(uint8_t passs, uint8_t user_index);
void save_password_new(uint8_t passs_new, uint8_t ID);

#ifdef __cplusplus  
}
#endif

#endif /* _USER_APP_H_ */