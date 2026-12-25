// Starts the Waveshare ESP32-S3-Touch-LCD-2's panel and touch chip, and hands both to Blood. Pins and
// panel settings are those of Waveshare's examples, waveshareteam/ESP32-S3-Touch-LCD-2.
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "esp_lcd_touch_cst816s.h"
#include "esp_log.h"
#include "paint.h"

#define LCD_W 240
#define LCD_H 320
#define PIN_BACKLIGHT GPIO_NUM_1  // on when high
#define PIN_SCLK GPIO_NUM_39
#define PIN_MOSI GPIO_NUM_38
#define PIN_MISO GPIO_NUM_40
#define PIN_LCD_DC GPIO_NUM_42
#define PIN_LCD_CS GPIO_NUM_45
#define PIN_SDA GPIO_NUM_48
#define PIN_SCL GPIO_NUM_47

#define TOUCH_REG_STAY_AWAKE 0xFE
// The chip smooths what it reports, every 17 ms, and falls behind the finger. Draw two steps ahead.
#define TOUCH_LEAD 2

static const char *TAG = "paint";

static esp_err_t new_panel(esp_lcd_panel_handle_t *panel)
{
    const spi_bus_config_t bus_config = {
        .sclk_io_num = PIN_SCLK,
        .mosi_io_num = PIN_MOSI,
        .miso_io_num = PIN_MISO,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = LCD_W * 40 * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus_config, SPI_DMA_CH_AUTO), TAG, "SPI bus");

    esp_lcd_panel_io_handle_t io;
    const esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = PIN_LCD_DC,
        .cs_gpio_num = PIN_LCD_CS,
        .pclk_hz = 80 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_config, &io), TAG, "panel SPI");

    const esp_lcd_panel_dev_config_t config = {
        .reset_gpio_num = GPIO_NUM_NC,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        // Blood's picture holds each pixel as the CPU does, low byte first.
        .data_endian = LCD_RGB_DATA_ENDIAN_LITTLE,
        .bits_per_pixel = 16,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(io, &config, panel), TAG, "ST7789");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(*panel), TAG, "ST7789 reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(*panel), TAG, "ST7789 start");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(*panel, true), TAG, "ST7789 colors");
    return esp_lcd_panel_disp_on_off(*panel, true);
}

static esp_err_t (*read_chip)(esp_lcd_touch_handle_t touch);
static bool touch_awake;

// The chip sleeps after a few seconds without a finger and answers nothing until the next touch, so
// a read that fails means that no finger is down. The first read that works tells it to stay awake.
static esp_err_t read_touch(esp_lcd_touch_handle_t touch)
{
    if (read_chip(touch) != ESP_OK) {
        touch->data.points = 0;
        touch_awake = false;
        return ESP_OK;
    }
    if (!touch_awake) {
        const uint8_t on = 1;
        touch_awake = esp_lcd_panel_io_tx_param(touch->io, TOUCH_REG_STAY_AWAKE, &on, 1) == ESP_OK;
        ESP_LOGI(TAG, "touch chip awake");
    }
    // A read may catch the chip between writing one coordinate and the other: read a new position again.
    static uint16_t x, y;
    if (touch->data.points && (touch->data.coords[0].x != x || touch->data.coords[0].y != y)) {
        if (read_chip(touch) != ESP_OK) touch->data.points = 0;
        x = touch->data.coords[0].x;
        y = touch->data.coords[0].y;
    }
    return ESP_OK;
}

static esp_err_t new_touch(esp_lcd_touch_handle_t *touch)
{
    i2c_master_bus_handle_t bus;
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = 0,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &bus), TAG, "I2C bus");

    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_i2c_config_t io_config = ESP_LCD_TOUCH_IO_I2C_CST816S_CONFIG();
    io_config.scl_speed_hz = 400000;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(bus, &io_config, &io), TAG, "touch I2C");
    const esp_lcd_touch_config_t config = {
        .x_max = LCD_W,
        .y_max = LCD_H,
        .rst_gpio_num = GPIO_NUM_NC,
        .int_gpio_num = GPIO_NUM_NC,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_touch_new_i2c_cst816s(io, &config, touch), TAG, "CST816");

    // Do not log every read while the chip sleeps.
    esp_log_level_set("CST816S", ESP_LOG_NONE);
    esp_log_level_set("i2c.master", ESP_LOG_NONE);
    esp_log_level_set("lcd_panel.io.i2c", ESP_LOG_NONE);
    read_chip = (*touch)->read_data;
    (*touch)->read_data = read_touch;
    return ESP_OK;
}

// Blood calls this once, when the first picture is on the panel.
void paint_ready(void)
{
    gpio_set_level(PIN_BACKLIGHT, 1);
    ESP_LOGI(TAG, "BLOOD OK: first picture drawn, %u bytes free, largest block %u",
             (unsigned)esp_get_free_heap_size(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

void app_main(void)
{
    // Keep the backlight off until there is a picture.
    gpio_set_level(PIN_BACKLIGHT, 0);
    ESP_ERROR_CHECK(gpio_set_direction(PIN_BACKLIGHT, GPIO_MODE_OUTPUT));

    esp_lcd_panel_handle_t panel;
    esp_lcd_touch_handle_t touch;
    ESP_ERROR_CHECK(new_panel(&panel));
    ESP_LOGI(TAG, "screen ready");
    ESP_ERROR_CHECK(new_touch(&touch));
    ESP_LOGI(TAG, "touch ready");

    int32_t err = paint_run((uint8_t *)panel, (uint8_t *)touch, LCD_W, LCD_H, TOUCH_LEAD, 0);
    ESP_LOGE(TAG, "stopped: %s, trap %d: %s", esp_err_to_name(err), (int)blood_last_trap_code(), blood_last_trap_msg());
}
