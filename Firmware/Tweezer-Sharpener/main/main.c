#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_adc/adc_oneshot.h"

// Flip to 0 when you wire up your real potentiometer
#define SIMULATE_POT    1

// Power Indicator
#define PIN_LED_PWR     GPIO_NUM_1

// Your OLED SPI Pins
#define PIN_OLED_CLK    GPIO_NUM_4
#define PIN_OLED_MOSI   GPIO_NUM_6
#define PIN_OLED_CS     GPIO_NUM_3
#define PIN_OLED_DC     GPIO_NUM_10
#define PIN_OLED_RES    GPIO_NUM_7

// PWM Output Pin (GPIO 5)
#define PIN_PWM_OUT     GPIO_NUM_5
#define PWM_TIMER       LEDC_TIMER_0
#define PWM_MODE        LEDC_LOW_SPEED_MODE
#define PWM_CHANNEL     LEDC_CHANNEL_0
#define PWM_FREQ_HZ     25000
#define PWM_DUTY_RES    LEDC_TIMER_10_BIT // 0..1023
#define PWM_MAX_DUTY    ((1 << PWM_DUTY_RES) - 1)

// Potentiometer Pin (GPIO 0 = ADC1 Channel 0 on ESP32-C3)
#define POT_ADC_CHANNEL ADC_CHANNEL_0

#define MAX_RPM 280

spi_device_handle_t spi;
adc_oneshot_unit_handle_t adc1_handle;

// Tiny 5x7 font for digits 0-9, letters needed, '%', and ':'
const uint8_t font5x7[][5] = {
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0 (index 0)
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1 (index 1)
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 2 (index 2)
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3 (index 3)
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4 (index 4)
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 5 (index 5)
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6 (index 6)
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 7 (index 7)
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 8 (index 8)
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // 9 (index 9)
    {0x7F, 0x09, 0x19, 0x29, 0x46}, // R (index 10)
    {0x7F, 0x09, 0x09, 0x09, 0x06}, // P (index 11)
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, // M (index 12)
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, // O (index 13)
    {0x01, 0x01, 0x7F, 0x01, 0x01}, // T (index 14)
    {0x23, 0x13, 0x08, 0x64, 0x62}, // % (index 15)
    {0x00, 0x36, 0x36, 0x00, 0x00}, // : (index 16)
    {0x00, 0x00, 0x00, 0x00, 0x00}  // Space (index 17)
};

void pwm_init(void) {
    ledc_timer_config_t timer_conf = {
        .speed_mode      = PWM_MODE,
        .duty_resolution = PWM_DUTY_RES,
        .timer_num       = PWM_TIMER,
        .freq_hz         = PWM_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&timer_conf);

    ledc_channel_config_t ch_conf = {
        .gpio_num   = PIN_PWM_OUT,
        .speed_mode = PWM_MODE,
        .channel    = PWM_CHANNEL,
        .intr_type  = LEDC_INTR_DISABLE,
        .timer_sel  = PWM_TIMER,
        .duty       = 0,
        .hpoint     = 0,
    };
    ledc_channel_config(&ch_conf);
}

void pwm_set_duty_percent(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;

    uint32_t duty = (uint32_t)((percent * PWM_MAX_DUTY) / 100);
    ledc_set_duty(PWM_MODE, PWM_CHANNEL, duty);
    ledc_update_duty(PWM_MODE, PWM_CHANNEL);
}

void oled_cmd(uint8_t cmd) {
    gpio_set_level(PIN_OLED_DC, 0);
    spi_transaction_t t = { .length = 8, .tx_buffer = &cmd };
    spi_device_polling_transmit(spi, &t);
}

void oled_data(uint8_t data) {
    gpio_set_level(PIN_OLED_DC, 1);
    spi_transaction_t t = { .length = 8, .tx_buffer = &data };
    spi_device_polling_transmit(spi, &t);
}

void oled_set_cursor(uint8_t page, uint8_t x) {
    uint8_t col = x + 2;
    oled_cmd(0xB0 + page);
    oled_cmd(0x00 | (col & 0x0F));
    oled_cmd(0x10 | ((col >> 4) & 0x0F));
}

void oled_clear(void) {
    for (uint8_t page = 0; page < 8; page++) {
        oled_set_cursor(page, 0);
        for (uint8_t col = 0; col < 128; col++) {
            oled_data(0x00);
        }
    }
}

int get_char_index(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c == 'R') return 10;
    if (c == 'P') return 11;
    if (c == 'M') return 12;
    if (c == 'O') return 13;
    if (c == 'T') return 14;
    if (c == '%') return 15;
    if (c == ':') return 16;
    return 17; // Space
}

void oled_print(uint8_t page, uint8_t x, const char *str) {
    oled_set_cursor(page, x);
    while (*str) {
        int idx = get_char_index(*str++);
        for (int i = 0; i < 5; i++) {
            oled_data(font5x7[idx][i]);
        }
        oled_data(0x00);
    }
}

void oled_draw_bar(uint8_t page, int percent) {
    oled_set_cursor(page, 4);
    int filled_cols = (percent * 120) / 100;

    oled_data(0xFF);
    for (int i = 0; i < 120; i++) {
        if (i < filled_cols) {
            oled_data(0xBD);
        } else {
            oled_data(0x81);
        }
    }
    oled_data(0xFF);
}

void app_main(void) {
    gpio_set_direction(PIN_OLED_DC, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_OLED_RES, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_OLED_RES, 0);
    vTaskDelay(pdMS_TO_TICKS(50));
    gpio_set_level(PIN_OLED_RES, 1);
    vTaskDelay(pdMS_TO_TICKS(50));

    gpio_set_direction(PIN_LED_PWR, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_LED_PWR, 1);

    pwm_init();

    spi_bus_config_t buscfg = {
        .mosi_io_num = PIN_OLED_MOSI,
        .miso_io_num = -1,
        .sclk_io_num = PIN_OLED_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
    };
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 1 * 1000 * 1000,
        .mode = 0,
        .spics_io_num = PIN_OLED_CS,
        .queue_size = 1,
    };
    spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    spi_bus_add_device(SPI2_HOST, &devcfg, &spi);

    adc_oneshot_unit_init_cfg_t init_config = { .unit_id = ADC_UNIT_1 };
    adc_oneshot_new_unit(&init_config, &adc1_handle);
    adc_oneshot_chan_cfg_t config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12,
    };
    adc_oneshot_config_channel(adc1_handle, POT_ADC_CHANNEL, &config);

    oled_cmd(0xAE);
    oled_cmd(0x8D);
    oled_cmd(0x14);
    oled_cmd(0xAF);
    oled_clear();

    char line_buf[32];

    while (1) {
        // Read real potentiometer (0 to 4095 -> 0% to 100%)
        int raw_adc = 0;
        adc_oneshot_read(adc1_handle, POT_ADC_CHANNEL, &raw_adc);
        int pot_percent = (raw_adc * 100) / 4095;
        if (pot_percent > 100) pot_percent = 100;
        int current_rpm = (pot_percent * MAX_RPM) / 100;

        // Drive GPIO 5 PWM from potentiometer percentage
        pwm_set_duty_percent(pot_percent);

        // Draw RPM on Page 1
        snprintf(line_buf, sizeof(line_buf), "RPM: %4d", current_rpm);
        oled_print(1, 10, line_buf);

        // Draw Potentiometer % on Page 4
        snprintf(line_buf, sizeof(line_buf), "POT: %3d%%", pot_percent);
        oled_print(4, 10, line_buf);

        // Draw visual bar on Page 6
        oled_draw_bar(6, pot_percent);

        vTaskDelay(pdMS_TO_TICKS(50)); // Refresh ~20 times per second
    }
}