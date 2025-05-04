#ifndef __oxii_wifi_manager_H
#define __oxii_wifi_manager_H

#include <stdbool.h>
#include "esp_err.h"
#include "esp_wifi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/
#define OXII_WIFI_SSID_LIST_SEPARATOR    0x06
#define OXII_WIFI_SSID_LIST_MAX_SIZE     500

/* Exported functions prototypes ---------------------------------------------*/
/**
 * @brief Khởi tạo WiFi station mode
 * 
 * @details Hàm này khởi tạo WiFi ở chế độ station và cấu hình các tham số cần thiết.
 * Cần gọi hàm này trước khi sử dụng các chức năng WiFi khác.
 * Hàm sẽ khởi tạo các thành phần cần thiết của WiFi và cấu hình các tham số mặc định.
 */
void oxii_wifi_manager_init(void);

/**
 * @brief Quét các mạng WiFi xung quanh
 * 
 * @details Hàm này thực hiện quét các mạng WiFi có sẵn trong phạm vi.
 * Kết quả quét có thể được lấy thông qua hàm oxii_wifi_manager_get_ssid_list().
 * Quá trình quét có thể mất vài giây để hoàn thành.
 * Hàm này hoạt động bất đồng bộ, kết quả quét sẽ được cập nhật sau khi quét xong.
 */
void oxii_wifi_manager_scan(void);

/**
 * @brief Lấy danh sách các mạng WiFi đã quét
 * 
 * @details Hàm này trả về danh sách các SSID đã quét được, được phân cách bởi ký tự OXII_WIFI_SSID_LIST_SEPARATOR.
 * Danh sách này được cập nhật sau mỗi lần gọi hàm oxii_wifi_manager_scan().
 * Kích thước tối đa của danh sách được định nghĩa bởi OXII_WIFI_SSID_LIST_MAX_SIZE.
 * 
 * @param[out] ssid_list Con trỏ để lưu danh sách SSID
 * @param[out] actual_size Con trỏ để lưu kích thước thực tế của danh sách
 * @return esp_err_t ESP_OK nếu lấy danh sách thành công, ngược lại trả về mã lỗi
 */
void oxii_wifi_manager_get_ssid_list(char *ssid_list_out, uint16_t *actual_size);

#ifdef __cplusplus
}
#endif

#endif /* OXII_WIFI_MANAGER_H */
