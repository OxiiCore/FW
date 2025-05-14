Định dạng chuỗi JSON Cronjob

```json
{
  "d": {
    "i": 1, --> index (chưa biết là gì, có thể là ID node)
    "a": 1, --> action 1: thêm; 2: sửa; 3: xóa
    "s": {
      "e": 1,
      "j": [    --> định nghĩa Job
        0,
        0,
        17,     --> Giờ
        18      --> Phút
      ],
      "w": [    --> Lặp lại theo ngày
        1,      --> Thứ 2; chủ nhật là số 0
        3,
        5
      ]
    },
    "b": 17  --> button (17 tắc vụ bật; 16 tác vụ tắt)
  }
}
```
