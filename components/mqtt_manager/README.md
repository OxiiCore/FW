# OXII Parse JSON APIs

Module này cung cấp các hàm để phân tích cú pháp JSON cho các chức năng khác nhau trong hệ thống.

## Các API

### 1. oxii_parse_json_cron_job()

```c
bool oxii_parse_json_cron_job(const char *json_string, oxii_cron_job_t *data)
```

Phân tích chuỗi JSON để lấy thông tin lịch trình (cron job).

**Tham số:**
- `json_string`: Chuỗi JSON đầu vào
- `data`: Con trỏ đến struct `oxii_cron_job_t` để lưu kết quả

**Định dạng JSON:**
```json
{
    "d": {
        "i": <index>,   // Vị trí trong danh sách, bắt đầu là 1
        "a": <action>,  // 1 là add, 2 là delete
        "b": <button_value>,  // Giá trị 8-bit: [EEEE|SSSS] 
                             // EEEE (4 bit MSB): Enable cho 4 button (1=cho phép, 0=không cho phép)
                             // SSSS (4 bit LSB): Trạng thái cho 4 button (1=bật, 0=tắt)
                             // Mỗi bit tương ứng với một button, từ LSB đến MSB
        "s": {
            "e": <enable>,
            "j": [day, month, hour, minute], //Nếu không lặp lại thì trường này mới có thông tin
                                           //(ngày hôm nay)
            "w": [<weekdays>]       // Chủ nhật bắt đầu từ số 0 [0,2,3]: chủ nhật, thứ 3, thứ 4
        }
    }
}
{
  "d": {
    "i": 1,
    "a": 1,
    "s": {
      "e": 1,
      "j": [
        0,
        0,
        20,
        51
      ],
      "w": [
        2,
        3,
        4,
        0
      ]
    },
    "b": 16
  }
}
```

**Giá trị trả về:**
- `true`: Phân tích thành công
- `false`: Phân tích thất bại

### 2. oxii_print_cron_job_data()

```c
void oxii_print_cron_job_data(oxii_cron_job_t *data)
```

In thông tin lịch trình ra console để debug.

**Tham số:**
- `data`: Con trỏ đến struct chứa thông tin lịch trình

### 3. oxii_parse_json_switch_data()

```c
int oxii_parse_json_switch_data(const char *data, size_t len)
```

Phân tích JSON để lấy trạng thái công tắc.

**Tham số:**
- `data`: Chuỗi JSON đầu vào
- `len`: Độ dài chuỗi JSON

**Định dạng JSON:**
```json
{
    "d": <status>
}
```

**Giá trị trả về:**
- `-1`: Lỗi
- Giá trị khác: Trạng thái công tắc

### 4. oxii_parse_json_string_to_child_topic()

```c
int oxii_parse_json_string_to_child_topic(const char *topic, size_t topic_len, oxii_mqtt_topic_info_t *info)
```

Phân tích chuỗi topic MQTT để lấy thông tin thiết bị.

**Tham số:**
- `topic`: Chuỗi topic MQTT
- `topic_len`: Độ dài chuỗi topic
- `info`: Con trỏ đến struct lưu thông tin topic

**Giá trị trả về:**
- `0`: Thành công
- `-1`: Tham số không hợp lệ
- `-2`: Không phải topic CP
- `-3`: Thiếu thông tin cần thiết
