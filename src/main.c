#include "wifi.h"
#include "audio.h"

#include "screen.h"

void app_main(void) {
    vTaskDelay(pdMS_TO_TICKS(2000));
    int MODE = 1;

    init_fs();
    init_io();
    if(MODE == 0) {
        // wifi_init_sta();
        // update_library();
    } else if(MODE == 1) {
        start_audio();
        init_spi_lcd();
        init_lvgl();
        draw_gui();

    }
}