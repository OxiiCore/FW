#include <zephyr/drivers/uart.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>

#define UART_DEVICE_NODE DT_CHOSEN(zephyr_shell_uart)
#define MSG_SIZE 32
static struct k_thread uart_process_thread_data;
K_THREAD_STACK_DEFINE(uart_process_stack, 1024);
K_MSGQ_DEFINE(uart_msgq, MSG_SIZE, 10, 4);
static const struct device *const uart_dev = DEVICE_DT_GET(UART_DEVICE_NODE);
static char rx_buf[MSG_SIZE];
static int rx_buf_pos;

void serial_cb(const struct device *dev, void *user_data)
{
    uint8_t c;
    while (uart_fifo_read(uart_dev, &c, 1) == 1) {
        if (c == '[') {
            rx_buf_pos = 0;
        } else if (c == ']' && rx_buf_pos > 0) {
            rx_buf[rx_buf_pos] = '\0';
            k_msgq_put(&uart_msgq, &rx_buf, K_NO_WAIT);
        } else if (rx_buf_pos < (sizeof(rx_buf) - 1)) {
            rx_buf[rx_buf_pos++] = c;
        }
    }
}
void uart_process_task(void *arg) {
    char tx_buf[MSG_SIZE];

    while (1) {
        if (k_msgq_get(&uart_msgq, &tx_buf, K_FOREVER) == 0) {
            printk("gia tri nhan duoc%s", tx_buf);

   
        }
    }
}

void main_uart_rec(void){
    char tx_buf[MSG_SIZE];
    int ret = uart_irq_callback_user_data_set(uart_dev, serial_cb, NULL);
    uart_irq_rx_enable(uart_dev);
	
	k_thread_create(&uart_process_thread_data, uart_process_stack, K_THREAD_STACK_SIZEOF(uart_process_stack),
                    uart_process_task, NULL, NULL, NULL, K_PRIO_COOP(7), 0, K_NO_WAIT);
}