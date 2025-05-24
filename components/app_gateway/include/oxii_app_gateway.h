#pragma once


#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Giao tiếp MQTT (Chỉ có gateway node)
void oxii_app_gateway_task(void *args);

#ifdef __cplusplus
}
#endif
