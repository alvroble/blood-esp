// Starts the Waveshare ESP32-P4-WIFI6-Touch-LCD-4B's panel and touch chip, and hands both to Blood.
// Pins, voltages and timings are those of Waveshare's board support package,
// waveshare/esp32_p4_wifi6_touch_lcd_4b.
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7703.h"
#include "esp_lcd_touch_gt911.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "paint.h"

#define LCD_SIZE 720
#define PIN_BACKLIGHT GPIO_NUM_26  // on when low
#define PIN_LCD_RESET GPIO_NUM_27
#define PIN_SDA GPIO_NUM_7
#define PIN_SCL GPIO_NUM_8

static const char *TAG = "paint";

static esp_err_t new_panel(esp_lcd_panel_handle_t *panel)
{
    esp_ldo_channel_handle_t dsi_power, io_power;
    const esp_ldo_channel_config_t dsi_ldo = { .chan_id = 3, .voltage_mv = 2500 };
    const esp_ldo_channel_config_t io_ldo = { .chan_id = 4, .voltage_mv = 3300 };
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&dsi_ldo, &dsi_power), TAG, "DSI power");
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&io_ldo, &io_power), TAG, "3.3 V power");

    esp_lcd_dsi_bus_handle_t bus;
    const esp_lcd_dsi_bus_config_t bus_config = {
        .num_data_lanes = 2,
        .lane_bit_rate_mbps = 480,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_config, &bus), TAG, "DSI bus");

    esp_lcd_panel_io_handle_t io;
    const esp_lcd_dbi_io_config_t io_config = { .lcd_cmd_bits = 8, .lcd_param_bits = 8 };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(bus, &io_config, &io), TAG, "panel commands");

    esp_lcd_dpi_panel_config_t dpi = ST7703_720_720_PANEL_60HZ_DPI_CONFIG(LCD_COLOR_PIXEL_FORMAT_RGB565);
    // The CPU copies pixels, so a draw is over when the call returns and Blood may paint again.
    dpi.flags.use_dma2d = false;
    st7703_vendor_config_t vendor = {
        .mipi_config = { .dsi_bus = bus, .dpi_config = &dpi },
        .flags = { .use_mipi_interface = 1 },
    };
    const esp_lcd_panel_dev_config_t config = {
        .reset_gpio_num = PIN_LCD_RESET,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7703(io, &config, panel), TAG, "ST7703");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(*panel), TAG, "ST7703 reset");
    return esp_lcd_panel_init(*panel);
}

static esp_err_t new_touch(esp_lcd_touch_handle_t *touch)
{
    i2c_master_bus_handle_t bus;
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = 1,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &bus), TAG, "I2C bus");

    // The GT911 answers at one of two addresses, chosen when it powers up.
    esp_lcd_panel_io_i2c_config_t io_config = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();
    io_config.scl_speed_hz = 400000;
    if (i2c_master_probe(bus, io_config.dev_addr, 100) != ESP_OK) {
        io_config.dev_addr = ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP;
    }
    esp_lcd_panel_io_handle_t io;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(bus, &io_config, &io), TAG, "touch I2C");
    const esp_lcd_touch_config_t config = {
        .x_max = LCD_SIZE,
        .y_max = LCD_SIZE,
        .rst_gpio_num = GPIO_NUM_NC,
        .int_gpio_num = GPIO_NUM_NC,
    };
    return esp_lcd_touch_new_i2c_gt911(io, &config, touch);
}

// Blood calls this once, when the first picture is on the panel.
void paint_ready(void)
{
    gpio_set_level(PIN_BACKLIGHT, 0);
    ESP_LOGI(TAG, "BLOOD OK: first picture drawn, %u bytes free, largest block %u",
             (unsigned)esp_get_free_heap_size(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

void app_main(void)
{
    // Keep the backlight off until there is a picture.
    gpio_set_level(PIN_BACKLIGHT, 1);
    ESP_ERROR_CHECK(gpio_set_direction(PIN_BACKLIGHT, GPIO_MODE_OUTPUT));

    esp_lcd_panel_handle_t panel;
    esp_lcd_touch_handle_t touch;
    ESP_ERROR_CHECK(new_panel(&panel));
    ESP_LOGI(TAG, "screen ready");
    ESP_ERROR_CHECK(new_touch(&touch));
    ESP_LOGI(TAG, "touch ready");

    int32_t err = paint_run((uint8_t *)panel, (uint8_t *)touch, LCD_SIZE, LCD_SIZE, 0, 0);
    ESP_LOGE(TAG, "stopped: %s, trap %d: %s", esp_err_to_name(err), (int)blood_last_trap_code(), blood_last_trap_msg());
}
