/*
 * SPDX-FileCopyrightText: 2021-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>
#include <stdlib.h>
#include <sys/cdefs.h>
#include "sdkconfig.h"

#if CONFIG_LCD_ENABLE_DEBUG_LOG
// The local log level must be defined before including esp_log.h
// Set the maximum log level for this source file
#define LOG_LOCAL_LEVEL ESP_LOG_DEBUG
#endif

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_lcd_panel_interface.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_commands.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_compiler.h"
#include "esp_lcd_panel_nv3030.h"

#define NV3030_CMD_RAMCTRL               0xb0
#define NV3030_DATA_LITTLE_ENDIAN_BIT    (1 << 3)

static const char *TAG = "lcd_panel.nv3030";

static esp_err_t panel_nv3030_del(esp_lcd_panel_t *panel);
static esp_err_t panel_nv3030_reset(esp_lcd_panel_t *panel);
static esp_err_t panel_nv3030_init(esp_lcd_panel_t *panel);
static esp_err_t panel_nv3030_draw_bitmap(esp_lcd_panel_t *panel, int x_start, int y_start, int x_end, int y_end,
                                          const void *color_data);
static esp_err_t panel_nv3030_invert_color(esp_lcd_panel_t *panel, bool invert_color_data);
static esp_err_t panel_nv3030_mirror(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y);
static esp_err_t panel_nv3030_swap_xy(esp_lcd_panel_t *panel, bool swap_axes);
static esp_err_t panel_nv3030_set_gap(esp_lcd_panel_t *panel, int x_gap, int y_gap);
static esp_err_t panel_nv3030_disp_on_off(esp_lcd_panel_t *panel, bool off);
static esp_err_t panel_nv3030_sleep(esp_lcd_panel_t *panel, bool sleep);

typedef struct {
    esp_lcd_panel_t base;
    esp_lcd_panel_io_handle_t io;
    int reset_gpio_num;
    bool reset_level;
    int x_gap;
    int y_gap;
    uint8_t fb_bits_per_pixel;
    uint8_t madctl_val;    // save current value of LCD_CMD_MADCTL register
    uint8_t colmod_val;    // save current value of LCD_CMD_COLMOD register
    uint8_t ramctl_val_1;
    uint8_t ramctl_val_2;
} nv3030_panel_t;

esp_err_t
esp_lcd_new_panel_nv3030(const esp_lcd_panel_io_handle_t io, const esp_lcd_panel_dev_config_t *panel_dev_config,
                         esp_lcd_panel_handle_t *ret_panel)
{
#if CONFIG_LCD_ENABLE_DEBUG_LOG
    esp_log_level_set(TAG, ESP_LOG_DEBUG);
#endif
    esp_err_t ret = ESP_OK;
    nv3030_panel_t *nv3030 = NULL;
    ESP_GOTO_ON_FALSE(io && panel_dev_config && ret_panel, ESP_ERR_INVALID_ARG, err, TAG, "invalid argument");
    // leak detection of nv3030 because saving nv3030->base address
    ESP_COMPILER_DIAGNOSTIC_PUSH_IGNORE("-Wanalyzer-malloc-leak")
    nv3030 = calloc(1, sizeof(nv3030_panel_t));
    ESP_GOTO_ON_FALSE(nv3030, ESP_ERR_NO_MEM, err, TAG, "no mem for nv3030 panel");

    if (panel_dev_config->reset_gpio_num >= 0) {
        gpio_config_t io_conf = {
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = 1ULL << panel_dev_config->reset_gpio_num,
        };
        ESP_GOTO_ON_ERROR(gpio_config(&io_conf), err, TAG, "configure GPIO for RST line failed");
    }

    switch (panel_dev_config->rgb_ele_order) {
    case LCD_RGB_ELEMENT_ORDER_RGB:
        nv3030->madctl_val = 0;
        break;
    case LCD_RGB_ELEMENT_ORDER_BGR:
        nv3030->madctl_val |= LCD_CMD_BGR_BIT;
        break;
    default:
        ESP_GOTO_ON_FALSE(false, ESP_ERR_NOT_SUPPORTED, err, TAG, "unsupported RGB element order");
        break;
    }

    uint8_t fb_bits_per_pixel = 0;
    switch (panel_dev_config->bits_per_pixel) {
    case 16: // RGB565
        nv3030->colmod_val = 0x55;
        fb_bits_per_pixel = 16;
        break;
    case 18: // RGB666
        nv3030->colmod_val = 0x66;
        // each color component (R/G/B) should occupy the 6 high bits of a byte, which means 3 full bytes are required for a pixel
        fb_bits_per_pixel = 24;
        break;
    default:
        ESP_GOTO_ON_FALSE(false, ESP_ERR_NOT_SUPPORTED, err, TAG, "unsupported pixel width");
        break;
    }

    nv3030->ramctl_val_1 = 0x00;
    nv3030->ramctl_val_2 = 0xf0;    // Use big endian by default
    if ((panel_dev_config->data_endian) == LCD_RGB_DATA_ENDIAN_LITTLE) {
        // Use little endian
        nv3030->ramctl_val_2 |= NV3030_DATA_LITTLE_ENDIAN_BIT;
    }

    nv3030->io = io;
    nv3030->fb_bits_per_pixel = fb_bits_per_pixel;
    nv3030->reset_gpio_num = panel_dev_config->reset_gpio_num;
    nv3030->reset_level = panel_dev_config->flags.reset_active_high;
    nv3030->base.del = panel_nv3030_del;
    nv3030->base.reset = panel_nv3030_reset;
    nv3030->base.init = panel_nv3030_init;
    nv3030->base.draw_bitmap = panel_nv3030_draw_bitmap;
    nv3030->base.invert_color = panel_nv3030_invert_color;
    nv3030->base.set_gap = panel_nv3030_set_gap;
    nv3030->base.mirror = panel_nv3030_mirror;
    nv3030->base.swap_xy = panel_nv3030_swap_xy;
    nv3030->base.disp_on_off = panel_nv3030_disp_on_off;
    nv3030->base.disp_sleep = panel_nv3030_sleep;
    *ret_panel = &(nv3030->base);
    ESP_LOGD(TAG, "new nv3030 panel @%p", nv3030);

    return ESP_OK;

err:
    if (nv3030) {
        if (panel_dev_config->reset_gpio_num >= 0) {
            gpio_reset_pin(panel_dev_config->reset_gpio_num);
        }
        free(nv3030);
    }
    return ret;
    ESP_COMPILER_DIAGNOSTIC_POP("-Wanalyzer-malloc-leak")
}

static esp_err_t panel_nv3030_del(esp_lcd_panel_t *panel)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);

    if (nv3030->reset_gpio_num >= 0) {
        gpio_reset_pin(nv3030->reset_gpio_num);
    }
    ESP_LOGD(TAG, "del nv3030 panel @%p", nv3030);
    free(nv3030);
    return ESP_OK;
}

static esp_err_t panel_nv3030_reset(esp_lcd_panel_t *panel)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);
    esp_lcd_panel_io_handle_t io = nv3030->io;

    // perform hardware reset
    if (nv3030->reset_gpio_num >= 0) {
        gpio_set_level(nv3030->reset_gpio_num, nv3030->reset_level);
        vTaskDelay(pdMS_TO_TICKS(110));
        gpio_set_level(nv3030->reset_gpio_num, !nv3030->reset_level);
        vTaskDelay(pdMS_TO_TICKS(10));
    } else { // perform software reset
        ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_SWRESET, NULL, 0), TAG,
                            "io tx param failed");
        vTaskDelay(pdMS_TO_TICKS(20)); // spec, wait at least 5m before sending new command
    }

    return ESP_OK;
}

typedef struct init_code_t {
    uint8_t command;
    uint8_t data[9];
    uint8_t length;
} init_code_t;

static const init_code_t init_code[] = {
    // Private access & OSC setting
    {0xfd, {0x06, 0x08}, 2},

    {0x60, {0x06},1},
    
    // Resolution setting
    {0x61, {0x07, 0x04}, 2},
    
    // Bias setting
    {0x62, {0x00, 0x44, 0x40}, 3},
    
    // VSP (Pump1) settings
    {0x65, {0x08, 0x10, 0x21}, 3},
    
    // VSN (Pump) settings
    {0x66, {0x08, 0x10, 0x21}, 3},
    
    // Pump select settings
    {0x67, {0x20, 0x40}, 2},
    
    // Gamma VAP/VAN
    {0x68, {0x9F, 0x30, 0x2a, 0x21}, 4},
    
    // Frame rate control
    {0xB1, {0x0f, 0x02, 0x01}, 3},
    
    // Control settings
    {0xB4, {0x01}, 1},
    
    // Porch settings
    {0xB5, {0x02, 0x02, 0x0a, 0x14}, 4},
    
    // Display function control
    {0xB6, {0x44, 0x00, 0x9f, 0x00, 0x02}, 5},
    
    // Source setting
    {0xE6, {0x00, 0xff}, 2},
    
    // Source timing
    {0xE7, {0x01, 0x04, 0x03, 0x03, 0x00, 0x12}, 6},
    
    // Source control
    {0xE8, {0x00, 0x50, 0x00}, 3},
    
    // Gate setting
    {0xEC, {0x52}, 1},
    
    // Gamma select
    {0xDF, {0x11}, 1},
    
    // Positive polarity gamma (E0)
    {0xE0, {0x04, 0x05, 0x0c, 0x0f, 0x0e, 0x10, 0x0C, 0x16}, 8},
    
    // Negative polarity gamma (E3)
    {0xE3, {0x16, 0x13, 0x10, 0x0d, 0x0e, 0x09, 0x04, 0x05}, 8},
    
    // Positive polarity red PRP (E1)
    {0xE1, {0x2F, 0x72}, 2},
    
    // Negative polarity red PRN (E4)
    {0xE4, {0x79, 0x2F}, 2},
    
    // Positive gamma adjustment (E2)
    {0xE2, {0x26, 0x1f, 0x23, 0x36, 0x38, 0x3f}, 6},
    
    // Negative gamma adjustment (E5)
    {0xE5, {0x3f, 0x3a, 0x36, 0x20, 0x27, 0x26}, 6},
    
    // Interface control
    {0xF6, {0x01, 0x30}, 2},
    
    // TE control
    {0xF1, {0x01, 0x01, 0x20}, 3},
    
    // Private access off
    {0xfd, {0xfa, 0xfc}, 2},
    
    // Pixel format
    {0x3a, {0x55}, 1},
    
    // Tearing effect line
    {0x35, {0x00}, 1},
    
    // Memory access control
    {0x36, {0x40}, 1}
};

static esp_err_t panel_nv3030_init(esp_lcd_panel_t *panel)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);
    esp_lcd_panel_io_handle_t io = nv3030->io;
    for(int i = 0; i < sizeof(init_code)/sizeof(init_code_t); i++){
        ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, init_code[i].command, init_code[i].data, init_code[i].length), TAG, "init code send fail, index:%d",i);
    }

    // LCD goes into sleep mode and display will be turned off after power on reset, exit sleep mode first
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_SLPOUT, NULL, 0), TAG,
                        "io tx param failed");
    vTaskDelay(pdMS_TO_TICKS(200));
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_MADCTL, (uint8_t[]) {
        nv3030->madctl_val,
    }, 1), TAG, "io tx param failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_COLMOD, (uint8_t[]) {
        nv3030->colmod_val,
    }, 1), TAG, "io tx param failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, NV3030_CMD_RAMCTRL, (uint8_t[]) {
        nv3030->ramctl_val_1, nv3030->ramctl_val_2
    }, 2), TAG, "io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x29, NULL, 0), TAG,
                        "display on failed");
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x2c, NULL, 0), TAG,
                        "display on failed");

    return ESP_OK;
}

static esp_err_t panel_nv3030_draw_bitmap(esp_lcd_panel_t *panel, int x_start, int y_start, int x_end, int y_end,
                                          const void *color_data)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);
    esp_lcd_panel_io_handle_t io = nv3030->io;

    x_start += nv3030->x_gap;
    x_end += nv3030->x_gap;
    y_start += nv3030->y_gap;
    y_end += nv3030->y_gap;

    // define an area of frame memory where MCU can access
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_CASET, (uint8_t[]) {
        (x_start >> 8) & 0xFF,
        x_start & 0xFF,
        ((x_end - 1) >> 8) & 0xFF,
        (x_end - 1) & 0xFF,
    }, 4), TAG, "io tx param failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_RASET, (uint8_t[]) {
        (y_start >> 8) & 0xFF,
        y_start & 0xFF,
        ((y_end - 1) >> 8) & 0xFF,
        (y_end - 1) & 0xFF,
    }, 4), TAG, "io tx param failed");
    // transfer frame buffer
    size_t len = (x_end - x_start) * (y_end - y_start) * nv3030->fb_bits_per_pixel / 8;
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_color(io, LCD_CMD_RAMWR, color_data, len), TAG, "io tx color failed");

    return ESP_OK;
}

static esp_err_t panel_nv3030_invert_color(esp_lcd_panel_t *panel, bool invert_color_data)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);
    esp_lcd_panel_io_handle_t io = nv3030->io;
    int command = 0;
    if (invert_color_data) {
        command = LCD_CMD_INVON;
    } else {
        command = LCD_CMD_INVOFF;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, command, NULL, 0), TAG,
                        "io tx param failed");
    return ESP_OK;
}

static esp_err_t panel_nv3030_mirror(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);
    esp_lcd_panel_io_handle_t io = nv3030->io;
    if (mirror_x) {
        nv3030->madctl_val |= LCD_CMD_MX_BIT;
    } else {
        nv3030->madctl_val &= ~LCD_CMD_MX_BIT;
    }
    if (mirror_y) {
        nv3030->madctl_val |= LCD_CMD_MY_BIT;
    } else {
        nv3030->madctl_val &= ~LCD_CMD_MY_BIT;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_MADCTL, (uint8_t[]) {
        nv3030->madctl_val
    }, 1), TAG, "io tx param failed");
    return ESP_OK;
}

static esp_err_t panel_nv3030_swap_xy(esp_lcd_panel_t *panel, bool swap_axes)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);
    esp_lcd_panel_io_handle_t io = nv3030->io;
    if (swap_axes) {
        nv3030->madctl_val |= LCD_CMD_MV_BIT;
    } else {
        nv3030->madctl_val &= ~LCD_CMD_MV_BIT;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_MADCTL, (uint8_t[]) {
        nv3030->madctl_val
    }, 1), TAG, "io tx param failed");
    return ESP_OK;
}

static esp_err_t panel_nv3030_set_gap(esp_lcd_panel_t *panel, int x_gap, int y_gap)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);
    nv3030->x_gap = x_gap;
    nv3030->y_gap = y_gap;
    return ESP_OK;
}

static esp_err_t panel_nv3030_disp_on_off(esp_lcd_panel_t *panel, bool on_off)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);
    esp_lcd_panel_io_handle_t io = nv3030->io;
    int command = 0;
    if (on_off) {
        command = LCD_CMD_DISPON;
    } else {
        command = LCD_CMD_DISPOFF;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, command, NULL, 0), TAG,
                        "io tx param failed");
    return ESP_OK;
}

static esp_err_t panel_nv3030_sleep(esp_lcd_panel_t *panel, bool sleep)
{
    nv3030_panel_t *nv3030 = __containerof(panel, nv3030_panel_t, base);
    esp_lcd_panel_io_handle_t io = nv3030->io;
    int command = 0;
    if (sleep) {
        command = LCD_CMD_SLPIN;
    } else {
        command = LCD_CMD_SLPOUT;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, command, NULL, 0), TAG,
                        "io tx param failed");
    vTaskDelay(pdMS_TO_TICKS(100));

    return ESP_OK;
}
