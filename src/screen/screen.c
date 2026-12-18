#include "screen.h"

esp_lcd_panel_handle_t panel_handle = NULL;
esp_lcd_panel_io_handle_t io_handle = NULL;
lv_display_t *disp = nullptr;


void init_spi_lcd(void) {
    ESP_LOGI("SCREEN", "Begin Initializing SPI screen");
    spi_bus_config_t buscfg = {
        .sclk_io_num = PIN_CLK,
        .mosi_io_num = PIN_DIN,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 240 * 80 * sizeof(uint16_t)
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = PIN_DC,
        .cs_gpio_num = PIN_CS,
        .pclk_hz = 40 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_config, &io_handle));

        // 3. Install Controller Driver (e.g., ST7789)
    // esp_lcd_panel_handle_t panel_handle = NULL;
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = PIN_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io_handle, &panel_config, &panel_handle));

    // 4. Reset, Initialize, and Power On
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, true));
    // ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));
    gpio_set_direction(PIN_BL, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_BL, 1);

    ESP_LOGI("SCREEN","Done initializing SPI screen");
}

void init_lvgl(void) {
        // 4. Initialize LVGL Port
    lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    lvgl_cfg.task_priority = 5;
    lvgl_cfg.task_affinity = 0;
    ESP_ERROR_CHECK(lvgl_port_init(&lvgl_cfg));

    // 5. Register the SPI Display with LVGL
    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = io_handle,
        .panel_handle = panel_handle,
        .buffer_size = LCD_H_RES * 40, // 40 lines buffer in DMA memory
        .double_buffer = false,
        .hres = LCD_H_RES,
        .vres = LCD_V_RES,
        .monochrome = false,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .rotation = {
            .swap_xy = false,
            .mirror_x = true, // FOR WOKWI
            .mirror_y = false,
        },
        .flags = {
            .buff_dma = true,
            .swap_bytes = true, // Fixes SPI endianness automatically
            .buff_spiram = false,
        }
    };
    disp = lvgl_port_add_disp(&disp_cfg);

}


void update(lv_obj_t *scr) {
    update_footer_graphic(scr);
    update_fs_graphic(scr);
    update_queue_graphic(scr);
}

void draw_gui(void) {
    init_fs_graphic();
    init_footer_graphic();
    if (lvgl_port_lock(0)) {
        lv_display_set_rotation(disp, LV_DISPLAY_ROTATION_270);

        // Draw your landscape UI here (screen is now 320x240)
        lv_obj_t *scr = lv_display_get_screen_active(disp);
        render_footer_graphic(scr);
        render_fs_graphic(scr);
        render_queue_graphic(scr);

        lvgl_port_unlock();
    }
    xTaskCreatePinnedToCore(
        fs_task, "fs_task", 3072, NULL, 4, NULL, 0
    );
    xTaskCreatePinnedToCore(
        queue_task, "queue_task", 3072, NULL, 4, NULL, 0
    );
    while(1) {
        if (lvgl_port_lock(0)) {
            lv_obj_t *scr = lv_display_get_screen_active(disp);
            update(scr);
            lvgl_port_unlock();
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}