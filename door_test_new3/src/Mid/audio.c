#include "door.h"


struct gpio_dt_spec CS_audio = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led3), gpios,
{0});
struct gpio_dt_spec BUSY_audio = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led44), gpios,
{0});
struct gpio_dt_spec CLK_audio = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led55), gpios,
{0});
struct gpio_dt_spec DI_audio = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led66), gpios,
{0});

void WT588D_Init(){
    if (!device_is_ready(CS_audio.port)) {
    printf("Error: CS_audio\n");
    return;
    }
        if (!device_is_ready(BUSY_audio.port)) {
    printf("Error: BUSY_audio\n");
    return;
    }
        if (!device_is_ready(CLK_audio.port)) {
    printf("Error: CLK_audio\n");
    return;
    }
        if (!device_is_ready(DI_audio.port)) {
    printf("Error: DI_audio\n");
    return;
    }
    gpio_pin_configure_dt(&CS_audio, GPIO_OUTPUT_HIGH);
    gpio_pin_configure_dt(&BUSY_audio, GPIO_OUTPUT_HIGH);
    gpio_pin_configure_dt(&CLK_audio, GPIO_OUTPUT_HIGH);
    gpio_pin_configure_dt(&DI_audio, GPIO_OUTPUT_HIGH);

}

void CS_set(){
    gpio_pin_set_dt(&CS_audio,1);
    gpio_pin_set_dt(&BUSY_audio,1);
    gpio_pin_set_dt(&CLK_audio,1);
    gpio_pin_set_dt(&DI_audio,1);

}
void CS_reset(){
    gpio_pin_set_dt(&CS_audio,0);
    gpio_pin_set_dt(&BUSY_audio,0);
    gpio_pin_set_dt(&CLK_audio,0);
    gpio_pin_set_dt(&DI_audio,0);

}
void AUDIO_Init(void){
    
        WT588D_Init();
    // AUDIO_Play_Without_Wait(HIGHT_SOUND);
}