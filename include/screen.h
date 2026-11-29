#ifndef SCREEN_H
#define SCREEN_H

#include <stdlib.h>
#include <esp_log.h>
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"
#include "driver/spi_master.h"
#include "freertos/FreeRTOS.h"
#include "fs.h"
#include "audio.h"
#include "pins.h"

#include "footer.h"
#include "fs_render.h"

// #define PIN_DIN 38
// #define PIN_CLK 39
// #define PIN_CS  40
// #define PIN_DC  41
// #define PIN_RST 42
// #define PIN_BL  21

#define LCD_H_RES 240
#define LCD_V_RES 320



void init_spi_lcd(void);
void init_lvgl(void);

void draw_gui(void);


#endif // SCREEN_H