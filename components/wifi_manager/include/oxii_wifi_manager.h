#ifndef __oxii_wifi_manager_H
#define __oxii_wifi_manager_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include "esp_err.h"
#include "esp_wifi.h"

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
esp_err_t oxii_wifi_manager_get_ssid_list(char *ssid_list_out, uint16_t *actual_size);

/**
 * @brief Kết nối đến mạng WiFi
 * 
 * @details Hàm này thực hiện kết nối đến mạng WiFi được chỉ định với SSID và mật khẩu tương ứng.
 * Quá trình kết nối có thể mất vài giây để hoàn thành.
 * Hàm sẽ tự động xử lý việc xác thực và thiết lập kết nối.
 * 
 * @param[in] ssid Tên mạng WiFi (SSID)
 * @param[in] password Mật khẩu của mạng WiFi
 * @return esp_err_t ESP_OK nếu kết nối thành công, ngược lại trả về mã lỗi
 */
esp_err_t oxii_wifi_manager_connect(const char *ssid, const char *password);

/**
 * @brief Ngắt kết nối khỏi mạng WiFi hiện tại
 * 
 * @details Hàm này thực hiện ngắt kết nối khỏi mạng WiFi đang kết nối.
 * Sau khi ngắt kết nối, thiết bị sẽ không còn kết nối đến mạng WiFi nào.
 * Hàm sẽ giải phóng các tài nguyên liên quan đến kết nối WiFi.
 * 
 * @return esp_err_t ESP_OK nếu ngắt kết nối thành công, ngược lại trả về mã lỗi
 */
esp_err_t oxii_wifi_manager_disconnect(void);

/**
 * @brief Kiểm tra trạng thái kết nối WiFi
 * 
 * @details Hàm này kiểm tra xem thiết bị có đang kết nối đến mạng WiFi hay không.
 * Có thể sử dụng hàm này để xác nhận trạng thái kết nối trước khi thực hiện các thao tác khác.
 * Hàm trả về trạng thái kết nối hiện tại của thiết bị.
 * 
 * @return true nếu đang kết nối, false nếu chưa kết nối
 */
bool oxii_wifi_manager_is_connected(void);

/**
 * @brief Lấy cường độ tín hiệu WiFi
 * 
 * @details Hàm này trả về cường độ tín hiệu (RSSI) của mạng WiFi đang kết nối.
 * Giá trị RSSI càng cao (gần 0) thì tín hiệu càng mạnh.
 * Giá trị RSSI thường nằm trong khoảng từ -100 đến 0 dBm.
 * 
 * @return int8_t Cường độ tín hiệu theo đơn vị dBm
 */
int8_t oxii_wifi_manager_get_rssi(void);

/**
 * @brief Lấy địa chỉ IP của kết nối WiFi
 * 
 * @details Hàm này lấy địa chỉ IP của thiết bị khi đã kết nối thành công đến mạng WiFi.
 * Địa chỉ IP được cấp phát bởi DHCP server của mạng WiFi.
 * Hàm chỉ trả về địa chỉ IP khi thiết bị đã kết nối thành công.
 * 
 * @param[out] ip_addr Con trỏ để lưu địa chỉ IP
 * @return esp_err_t ESP_OK nếu lấy địa chỉ IP thành công, ngược lại trả về mã lỗi
 */
esp_err_t oxii_wifi_manager_get_ip(esp_ip4_addr_t *ip_addr);

#ifdef __cplusplus
}
#endif

#endif /* OXII_WIFI_MANAGER_H */
