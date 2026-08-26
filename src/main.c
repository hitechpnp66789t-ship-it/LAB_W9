#include <stdio.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <driver/gpio.h>
#include <esp_adc/adc_oneshot.h>
#include <esp_err.h>
#include "driver/ledc.h"
#include <esp_timer.h>
#include <freertos/queue.h>

#define LED1 18
#define LED3 22
#define SW1 4  

#define ADC_PIN ADC_CHANNEL_8 
#define ADC_UNIT ADC_UNIT_2 
#define ADC_BITWIDTH ADC_BITWIDTH_12 
#define ADC_ATTEN ADC_ATTEN_DB_12 

#define LEDC_TIMER LEDC_TIMER_0
#define LEDC_MODE LEDC_LOW_SPEED_MODE
#define LEDC_OUTPUT_IO 19
#define LEDC_CHANNEL LEDC_CHANNEL_0
#define LEDC_DUTY_RES LEDC_TIMER_10_BIT
#define LEDC_CLK_SRC LEDC_AUTO_CLK
#define LEDC_FREQUENCY 2500

TaskHandle_t t1 = NULL;
volatile int st = 0; 

static void IRAM_ATTR isr(void* p) {
    static uint32_t t = 0;
    uint32_t now = esp_timer_get_time() / 1000;
    if (now - t > 200) { 
        st = !st;
        t = now;
    }
}

static void config_led(void){
   gpio_reset_pin(LED1);
   gpio_set_direction(LED1, GPIO_MODE_INPUT_OUTPUT);
   
   gpio_reset_pin(LED3);
   gpio_set_direction(LED3, GPIO_MODE_INPUT_OUTPUT);
   gpio_set_level(LED3, 0); 
   
   gpio_reset_pin(SW1);
   gpio_set_direction(SW1, GPIO_MODE_INPUT);
   gpio_set_pull_mode(SW1, GPIO_PULLUP_ONLY);
   gpio_set_intr_type(SW1, GPIO_INTR_NEGEDGE); 
   gpio_install_isr_service(0);
   gpio_isr_handler_add(SW1, isr, NULL);
}

void task_blinkLED(void *pvParameters)
{
 while (1)
 {
 gpio_set_level(LED1, !gpio_get_level(LED1));
 vTaskDelay(200 / portTICK_PERIOD_MS);
 }
}

void task_ledState(void *pvParameters)
{
 while (1)
 {
 ESP_LOGI("","LED1 : Status -> %d",gpio_get_level(LED1));
 vTaskDelay(500 / portTICK_PERIOD_MS);
 }
}

void getAdcGenPwm(void *pvParameters)
{
    int adc_value;
    adc_oneshot_unit_handle_t adc_handle;
    adc_oneshot_unit_init_cfg_t init_config = {
    .unit_id = ADC_UNIT,
    .clk_src = ADC_RTC_CLK_SRC_DEFAULT,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc_handle));
    adc_oneshot_chan_cfg_t config = {
    .bitwidth = ADC_BITWIDTH,
    .atten = ADC_ATTEN,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, ADC_PIN, &config));

 ledc_timer_config_t ledc_timer = {
 .speed_mode = LEDC_MODE,
 .duty_resolution = LEDC_DUTY_RES,
 .timer_num = LEDC_TIMER,
 .freq_hz = LEDC_FREQUENCY,
 .clk_cfg = LEDC_CLK_SRC,
 };
 ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));
 ledc_channel_config_t ledc_channel = {
 .speed_mode = LEDC_MODE,
 .channel = LEDC_CHANNEL,
 .timer_sel = LEDC_TIMER,
 .gpio_num = LEDC_OUTPUT_IO,
 .duty = 0,
 .hpoint = 0,
 };
 ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));

 while (1)
 {
 ESP_ERROR_CHECK(adc_oneshot_read(adc_handle, ADC_PIN, &adc_value));
 ESP_LOGI("ADC", "Value: %d", adc_value);
 ESP_ERROR_CHECK(ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, adc_value));
 ESP_ERROR_CHECK(ledc_update_duty(LEDC_MODE, LEDC_CHANNEL));
 vTaskDelay(300 / portTICK_PERIOD_MS);
 }
}

void B6712310Suspend(void *p)
{
    int old_st = 0;
    while (1)
    {
        if (st == 1) { 
            if (old_st == 0) {
                vTaskSuspend(t1); 
                gpio_set_level(LED1, 0);
                old_st = 1;
            }
            gpio_set_level(LED3, !gpio_get_level(LED3)); 
            vTaskDelay(100 / portTICK_PERIOD_MS);        
        } else { 
            if (old_st == 1) {
                vTaskResume(t1);         
                gpio_set_level(LED3, 0); 
                old_st = 0;
            }
            vTaskDelay(50 / portTICK_PERIOD_MS);
        }
    }
}

void app_main(void)
{
 config_led();
  
 xTaskCreatePinnedToCore(task_blinkLED,"Task Blink LED",1024,NULL,3,&t1,0);
 xTaskCreatePinnedToCore(task_ledState,"Task ledState",2048,NULL,3,NULL,1);
 xTaskCreatePinnedToCore(getAdcGenPwm,"Task getAdcGenPwm",2048,NULL,3,NULL,1);
 xTaskCreatePinnedToCore(B6712310Suspend,"B6712310Suspend",1024,NULL,3,NULL,1);
}