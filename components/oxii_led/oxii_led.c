/**
 ******************************************************************************
 * @file    oxii_led.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/


/*******************************************************************************
 * Include
 ******************************************************************************/
#include "oxii_led.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define OXII_LEDC_DUTY_RESOLUTION   LEDC_TIMER_13_BIT
#define OXII_LEDC_MAX_DUTY    		(8192)
#define OXII_LED_OUTPUT_PIN_SEL  	((1ULL << OXII_LED_RGB_RED_PIN)     \
                                     | (1ULL << OXII_LED_RGB_GREEN_PIN) \
                                     | (1ULL << OXII_LED_RGB_BLUE_PIN))

#define OXII_LED_RGB_ON(led)        do { gpio_set_level(led, 0); } while (0);
#define OXII_LED_RGB_OFF(led)       do { gpio_set_level(led, 1); } while (0);

/*******************************************************************************
 * Variables
 ******************************************************************************/
static ledc_channel_config_t ledc_channel;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void oxii_led_rgb_init_gpio();
static void oxii_led_init_timer();
static void oxii_led_swicth_init();


/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void oxii_led_init()
{
    oxii_led_swicth_init();
    oxii_led_rgb_init_gpio();

    oxii_led_rgb_set_color(OXII_LED_RGB_COLOR_OFF);
	oxii_led_switch_set_percent(50);
}

void oxii_led_rgb_set_color(oxii_led_rgb_color_t color)
{
    switch (color) {
		case OXII_LED_RGB_COLOR_OFF:
            OXII_LED_RGB_OFF(OXII_LED_RGB_RED_PIN);
            OXII_LED_RGB_OFF(OXII_LED_RGB_GREEN_PIN);
            OXII_LED_RGB_OFF(OXII_LED_RGB_BLUE_PIN);
			break;

		case OXII_LED_RGB_COLOR_BLUE:
			OXII_LED_RGB_ON(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_GREEN:
			OXII_LED_RGB_OFF(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_RED:
			OXII_LED_RGB_OFF(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_YELLOW:
			OXII_LED_RGB_OFF(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_PINK:
			OXII_LED_RGB_ON(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_CYAN:
			OXII_LED_RGB_ON(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_WHITE:
            OXII_LED_RGB_ON(OXII_LED_RGB_RED_PIN);
            OXII_LED_RGB_ON(OXII_LED_RGB_GREEN_PIN);
            OXII_LED_RGB_ON(OXII_LED_RGB_BLUE_PIN);
			break;

        default:
            break;
	}
}

void oxii_led_switch_set_percent(uint8_t percent)
{
	if (percent > 100) {
		return;
	}
	
	uint32_t set_duty = OXII_LEDC_MAX_DUTY - OXII_LEDC_MAX_DUTY*((float)percent / 100);
	ledc_set_duty(ledc_channel.speed_mode, ledc_channel.channel, set_duty);
    ledc_update_duty(ledc_channel.speed_mode, ledc_channel.channel);
}

static void oxii_led_rgb_init_gpio()
{
    gpio_config_t io_conf;

	io_conf.intr_type = GPIO_INTR_DISABLE;

	io_conf.mode = GPIO_MODE_OUTPUT;
	io_conf.pin_bit_mask = OXII_LED_OUTPUT_PIN_SEL;
	io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
	io_conf.pull_up_en = GPIO_PULLUP_DISABLE;

	gpio_config(&io_conf);
}


static void oxii_led_swicth_init()
{
    oxii_led_init_timer();

	ledc_channel.channel = LEDC_CHANNEL_0;
	ledc_channel.duty = 0;
	ledc_channel.gpio_num = OXII_LED_SWITCH_PIN;
	ledc_channel.speed_mode = LEDC_LOW_SPEED_MODE;
	ledc_channel.hpoint = 0;
	ledc_channel.timer_sel = LEDC_TIMER_0;
	ledc_channel_config(&ledc_channel);
	//ledc_fade_func_install(0);
}

static void oxii_led_init_timer()
{
    ledc_timer_config_t timer_conf = {
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .timer_num        = LEDC_TIMER_0,
        .duty_resolution  = LEDC_TIMER_13_BIT,
        .freq_hz          = 5000,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    // Set configuration of timer0 for high speed channels
    ledc_timer_config(&timer_conf);
}

void oxii_led_rainbow_breath(void *args)
{
    const uint8_t rainbow_colors[][3] = {
        {1, 0, 0},    // Đỏ
        {1, 1, 0},    // Vàng
        {0, 1, 0},    // Lục
        {0, 1, 1},    // Cyan
        {0, 0, 1},    // Lam
        {1, 0, 1},    // Tím
        {1, 1, 1}     // Trắng
    };
    
    const int num_colors = sizeof(rainbow_colors) / sizeof(rainbow_colors[0]);
    const int fade_steps = 50;
    
    while(1) {
        for (int color_idx = 0; color_idx < num_colors; color_idx++) {
            // Fade in
            for (int step = 0; step < fade_steps; step++) {
                float brightness = (float)step / fade_steps;
                
                if (brightness > 0.5) {
                    gpio_set_level(OXII_LED_RGB_RED_PIN, rainbow_colors[color_idx][0] ? 0 : 1);
                    gpio_set_level(OXII_LED_RGB_GREEN_PIN, rainbow_colors[color_idx][1] ? 0 : 1);
                    gpio_set_level(OXII_LED_RGB_BLUE_PIN, rainbow_colors[color_idx][2] ? 0 : 1);
                } else {
                    gpio_set_level(OXII_LED_RGB_RED_PIN, 1);
                    gpio_set_level(OXII_LED_RGB_GREEN_PIN, 1);
                    gpio_set_level(OXII_LED_RGB_BLUE_PIN, 1);
                }
                
                vTaskDelay(pdMS_TO_TICKS(20));
            }
            
            // Giữ màu một lúc
            vTaskDelay(pdMS_TO_TICKS(500));
            
            // Fade out
            for (int step = fade_steps; step >= 0; step--) {
                float brightness = (float)step / fade_steps;
                
                if (brightness > 0.5) {
                    gpio_set_level(OXII_LED_RGB_RED_PIN, rainbow_colors[color_idx][0] ? 0 : 1);
                    gpio_set_level(OXII_LED_RGB_GREEN_PIN, rainbow_colors[color_idx][1] ? 0 : 1);
                    gpio_set_level(OXII_LED_RGB_BLUE_PIN, rainbow_colors[color_idx][2] ? 0 : 1);
                } else {
                    gpio_set_level(OXII_LED_RGB_RED_PIN, 1);
                    gpio_set_level(OXII_LED_RGB_GREEN_PIN, 1);
                    gpio_set_level(OXII_LED_RGB_BLUE_PIN, 1);
                }
                
                vTaskDelay(pdMS_TO_TICKS(20));
            }
            
            // Tắt LED trước khi chuyển màu
            gpio_set_level(OXII_LED_RGB_RED_PIN, 1);
            gpio_set_level(OXII_LED_RGB_GREEN_PIN, 1);
            gpio_set_level(OXII_LED_RGB_BLUE_PIN, 1);
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}