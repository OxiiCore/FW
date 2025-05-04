# 1. Coding standard
Lập trình nhúng C phải tuân thủ theo tiêu chuẩn như dưới đây.
-  **Bắt buộc**: những luật phải tuân theo dưới bất kỳ hoàn cảnh nào.
-  **Khuyến nghị**: hầu hết phải áp dụng trừ 1 số trường hợp đặc biệt.

### 1. Hỗ trợ kết hợp C++ và C (bắt buộc)
Để đảm bảo rằng mã nguồn của chúng ta (viết bằng C) tương thích được với C++ chúng ta cần thêm ở header file như sau:
```c
#ifdef __cplusplus
extern "C" {
#endif

void foo(void);
// other functions ...

#ifdef __cplusplus
}
#endif
```

### 2. Preprocessor
#### 2.1 Sử dụng bảo vệ tệp tiêu đề (Bắt buộc)
```c
#ifndef MY_FILE_H
#define MY_FILE_H

#include <stdint.h>

extern volatile uint64_t jiffies;
// ...

#endif // MY_FILE_H
```

#### 2.2 Preprocessor conditional compilation (Khuyến nghị)
Hạn chế sử dụng các câu lệnh biên dịch có điều kiện tiền xử lý như `#if` và `#ifdef`. Nếu sử dụng, tránh sử dụng các điều kiện tiền xử lý bên trong các hàm.
Nên dùng:
```c
#if !defined(LINUX_DBG)
#define sl_enable_interrupts() __restore_interrupt()
#define sl_disable_interrupts() __disable_interrupt()
#else
#define sl_enable_interrupts() (void)0
#define sl_disable_interrupts() (void)0
#endif

void sl_do_something(void)
{
	sl_enable_interrupts();
	sl_do_atomic_operation();
	sl_disable_interrupts();
}
```
Không nên:
```c
void sl_do_something(void)
{
#if !defined(LINUX_DBG)
__disable_interrupt();
#endif
sl_do_atomic_operation();
#ifndef LINUX_DBG
__restore_interrupt();
#endif
}
```

#### 2.3 Sử dụng chỉ thị tiền xử lý `#error` (khuyên dùng)
Để kiểm tra các kiều kiện thỏa mãn khi quá trình tiền xử lý diễn ra:
```c
#if (DEFAULT_SAMPLE_RATE8 == 44)
#define DEFAULT_SAMPLE_FREQ 44100
#elif (DEFAULT_SAMPLE_RATE8 == 48)
#define DEFAULT_SAMPLE_FREQ 48000
#else
#error Invalid value: DEFAULT_SAMPLE_RATE8
#endif
```

#### 2.4 Sử dụng chỉ thị tiền xử lý `#include` (Khuyến nghị)
Bạn nên cố gắng không đưa nhiều tệp tiêu đề hơn mức bạn thực sự cần vào một tệp C nhất định. Việc đưa nhiều hơn mức bạn cần sẽ làm tăng thời gian biên dịch và tăng khả năng xảy ra các tác dụng phụ không mong muốn. `<>` và `""` được trình biên dịch sử dụng để thay đổi đường dẫn tìm kiếm cho các tệp được đưa vào. Nói chung, `<>` chỉ nên được sử dụng cho các thư viện chuẩn C. `#include` thường không nên được sử dụng cho các tệp C.
```c
#include <stdlib.h>
#include "SI_C8051F850_Register_Enums.h"
#include "SI_Bluetooth_Init.h"
```

#### 2.5 Việc sử dụng bộ tiền xử lý ‘stringify' và 'concatenation’
Nên tránh hoặc hạn chế tối đa việc sử dụng bộ tiền xử lý 'stringify' hoặc các hoạt động nối chuỗi. Các thao tác như thế này có thể nhanh chóng trở nên khá phức tạp để hiểu, để bảo trì hoặc hoặc để gỡ lỗi và nên tránh bất cứ khi nào có thể.

### 3. Standard Libraries
#### 3.1 Sử dụng `stdint.h` and `stdbool.h` (Bắt buộc)
Điều này có nghĩa là bạn nên luôn sử dụng các kiểu C99 như `uint8_t`. Không sử dụng các kiểu khác như `U8` hoặc `UINT8` trừ khi cần thiết để duy trì khả năng tương thích với mã cũ hơn hoặc thư viện của bên thứ ba.

#### 3.2 Sử dụng `stdlib.h` (Khuyến nghị)
Bạn có thể sử dụng các hàm stdlib `memset`, `memcpy`, `memmove`, `memcmp`, `strcmp`, v.v. thay vì viết các vòng lặp for của riêng bạn. ARM Cortex-M nên sử dụng các phiên bản `stdlib` vì chúng thường được tối ưu hóa rất nhiều.

#### 3.3 Sử dụng bộ nhớ động / heap (Bắt buộc)
Phân bổ bộ nhớ động với `malloc()` và `free()` thường không nên được sử dụng, Vấn đề với `malloc()`/ `free()` là phân mảnh. Vì các hầu hết các MCU bị hạn chế về bộ nhớ và không có bộ nhớ ảo, `malloc()` có thể phân mảnh bộ nhớ theo thời gian, điều này đến lượt nó có thể khiến `malloc()` bị lỗi sau này.

### 4. Keywords
#### 4.1 Từ khóa `volatile` (Khuyến nghị)
Hãy cẩn thận khi sử dụng từ khóa `volatile`. Chỉ những biến/hằng số có thể ảnh hưởng hoặc có thể thay đổi giá trị từ bên ngoài ứng dụng nhúng mới được khai báo là `volatile`. Thông thường, các thanh ghi chức năng đặc biệt (SFR) là `volatile`.

#### 4.2 Từ khóa `__INLINE` (Khuyến nghị)
Chỉ những hàm toàn cục rất nhỏ (vài dòng mã) có thể được gọi từ nhiều tệp khác nhau mới có thể được dùng `__INLINE`, và các hàm `__INLINE` được khai báo ở tập tin `.h`, và cần được `extern`trong tập tin `.c`. Chúng ta không sử dụng `static inline`.

main.c
```c

#include "lib_temp.h"

int main (void)
{
	int temp;
	temp = temp_get_temp();

	return 0;
}
```
lib_temp.h
```c
__INLINE int temp_get_temp(void)
{
	return the_temp;
}
```
lib_temp.c
```c
// In case temp_get_temp() is not inlined, only one instance will be kept here.
extern __INLINE int temp_get_temp(void);
```

#### 4.3 Từ khóa `static` (Khuyến nghị)
Đối với các biến toàn cục của tệp (các biến toàn cục đối với tệp nhưng không hiển thị bên ngoài tệp) phải luôn sử dụng từ khóa `static`. Điều này cũng áp dụng cho bất kỳ hàm nào chỉ được sử dụng trong một tệp duy nhất.
Hãy ghi nhớ sự khác biệt giữa biến tĩnh ở cấp độ phạm vi tệp và biến tĩnh được khai báo trong hàm.
```c
// A variable that is only visible within a file
static uint32_t my_local_variable = 0xFF;

// A function that is used only within a file
static void do_something(void)
{
	// ...
}
```

### 5. Functions, Macro
#### 5.1 Các hàm trả về kiểu dữ liệu (Bắt buộc)
Không được sử dụng `bool`để chỉ thị trả về việc hàm đó thành công hoặc lỗi, nó chỉ dùng để chỉ thị hàm thực thi một điều kiện gì đó. Bắt buộc phải sử dụng các `typedef` trạng thái. Ví dụ như trong STM là `HAL_StatusTypeDef`

```c
// Don't do:
bool sl_do_something(sl_type_t *var)
{
	sl_status_t my_status;
	// [...]
	my_status = sli_do_anything(var);
	// [...]
	if (my_status == SL_STATUS_OK) {
		return true;
	} else {
		return false;
	}
}

sl_status_t sl_net_is_link_up(bool *is_up)
{
	// [...]
	*is_up = true;
}

// Instead do:
sl_status_t sl_do_something(sl_type_t *var)
{
	sl_status_t my_status;
	// [...]
	my_status = sli_do_anything(var);
	// [...]
	return my_status;
}

bool sl_net_is_link_up(void)
{
	// [...]
	return true;
}

sl_usbh_action_t sl_usbh_on_device_connection(void)
{
	// [...]
	return SL_USBH_ACTION_ACCEPT;
}

sl_usbd_handle_t sl_usbd_get_handle(uint8_t id)
{
	// [...]
	if (id < max_id) {
		return sli_usbd_handle_table[id];
	} else {
		//defined to something 	invalid and properly documented
		return SL_USBD_HANDLE_INVALID; 
	}
}
```

#### 5.2 Macros với side-effects (Khuyến nghị)
Các macro có thể có side-effects phải có chức năng giống nhau và được đặt tên phù hợp.

```c
#define sl_lock() do {__acquire_mutex(&sl_top_level_mutex);} while(0)
#define sl_unlock() do {__release_mutex(&sl_top_level_mutex);} while(0)
```

#### 5.3 Macros với statement(s) (Bắt buộc)
Nếu một macro mở rộng thành một hoặc nhiều câu lệnh đầy đủ, hãy đảm bảo rằng nó sử dụng dấu chấm phẩy tiếp theo. Hơn nữa, các macro nhiều câu lệnh phải được gói trong một khối. Các quy tắc này đảm bảo rằng macro mở rộng sẽ có cú pháp giống như một câu lệnh không phải là hợp chất. Nếu không, nó có thể gây ra việc phân tích cú pháp không mong muốn nếu ai đó sử dụng nó mà không có dấu ngoặc nhọn trong câu lệnh lựa chọn (`if (...) FOO();`) hoặc vòng lặp (`while (...) FOO();`).

```c
#define SLI_FOO(x, y) 					
					do { 				
						ga = (x); 		
						gb = (y); 		
						gc = ga + gb; 	
					} while (0)

#define sli_do_nothing() (void)0

void sl_bar(int baz)
{
	if (baz) {
		SLI_FOO(123, 321);
	} else {
		sli_do_nothing();
	}
}
```

#### 5.4 Macro chức năng có đối số (Bắt buộc)
Bắt buộc phải gói từng đối số và dấu `()`, có thể dùng hàm `static inline` để thay thế (khuyến nghị)

```c
#define sl_bar(x, y, z) (0xFFFF | ((x) & ((y) | (z))))
```

### 6. Coding style and formatting
#### 6.1 Ngắt các biểu thức dài (Bắt buộc)
```c
int bitmask = (OPTION_1
				| OPTION_2
				| (IS_THIS_SET ? OPTION_3 : OPTION_4));
```

#### 6.2 Bracing style (Bắt buộc)
Tất cả các khối `if/else/while/for/do-while` phải được bao quanh bởi dấu ngoặc nhọn, ngay cả khi chỉ có một câu lệnh trong khối.

```c
void sl_do_something(uint8_t bar)
{
	if (foo > bar) { // The preceding brace is *required*
		do_this();
	} else if (for < bar) {
		do_that();
	} else {
	do_another_thing();
}

if (foo > bar) {
	do_this();
}
  

typedef enum {
	SL_CARD_SPADE,
	SL_CARD_HEART,
	SL_CARD_CLUB,
	SL_CARD_DIAMOND
} sl_card_suit_t;
```

#### 6.3 Switch statements (Bắt buộc)
Theo mẫu dưới đây

```c

switch(baz) {
	case 1:
		sli_do_this();
		break;

	case 2:
		sli_do_that();
		// This case is meant to fall through to the next
	case 3: {
		sli_do_the_other_thing();
		break;
	}

	case 0:
	default:
		sli_do_what();
		break;
}
```

#### 6.4 Liệt kê các tham số hàm (Bắt buộc)
Bất cứ khi nào có danh sách các tham số hàm, tất cả chúng phải vừa trên một dòng hoặc được liệt kê một tham số trên mỗi dòng. Nếu được liệt kê trên các dòng riêng biệt, mỗi tham số có cùng mức thụt lề như tham số đầu tiên.

```c
void sl_do_something(int a,
					int b,
					int c,
					const char *string1,
					const char *string2)
{
	// ...
}

void sl_do_something2(int a, int b, int c)
{
	// ...
}
```

#### 6.5 Vị trí dấu hoa thị của con trỏ (Bắt buộc)
Khi khai báo một con trỏ tới một biến, dấu hoa thị của con trỏ phải được đặt cùng với tên biến, không phải cùng với kiểu biến.

```c
// Don't do:
char* c = (char*)a;
void sl_foo(uint32_t* bar);

// Instead do:
char *c = (char *)a;
void sl_foo(uint32_t *bar);
```

#### 6.6 Không trộn lẫn các khai báo kiểu con trỏ và giá trị (Bắt buộc)

```c
// Don't do:
uint32_t *a, b;

// Instead do:
uint32_t *a;
uint32_t b;
```

### 7. Đặt tên
- Đặt tên repo trên Git: `oxii_{tên MCU (stm32, esp32)}_{tên của board}_{fw, hw}`Ví dụ repo firmware cho board điều khiển tủ hút: `oxii_stm32_fumehood_controller_fw`
- Đặt tên file: `oxii_tên_mô_tả.c`, ví dụ chúng ta có file driver cho MAX31865: `oxii_max31865_spi.h`, `oxii_max31865_spi.c`
- Đặt tên hàm: `oxii_<tên_file>_<tên_hàm>`
```c
oxii_max31865_init() // Hàm khởi tạo
oxii_max31865_read() // Hàm đọc
oxii_max31865_calibrate_sensor() // Hiệu chuẩn Sensor
```
- Đặt tên biến: `init_default, prv_state...`
- Tên macro luôn được viết in hoa
```c
#define FOO_T 0
```
- Tên struct, union được thêm ký tự `_t` ở cuối. Luôn luôn xếp kiểu ký tự có size nhỏ nhất lên đầu để tránh việc padding khi compile.

```c
typedef struct
{
	uint8_t status;
	uint8_t cmd;
} ph_process_t;
```
