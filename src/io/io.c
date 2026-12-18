#include "io.h"

struct IO io = {
    .d_scroll = 0,
    .select = 0,
    .queue = 0,
    .back = 0,
    .d_vol = 0
};

void init_gpio() {
    gpio_config_t scroll_down_conf = {
        .pin_bit_mask = (1ULL << PIN_SCROLL_DOWN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&scroll_down_conf);
    gpio_config_t scroll_up_conf = {
        .pin_bit_mask = (1ULL << PIN_SCROLL_UP),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&scroll_up_conf);

    gpio_config_t vol_down_conf = {
        .pin_bit_mask = (1ULL << PIN_VOL_DOWN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&vol_down_conf);
    gpio_config_t vol_up_conf = {
        .pin_bit_mask = (1ULL << PIN_VOL_UP),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&vol_up_conf);

    gpio_config_t io_conf_3 = {
        .pin_bit_mask = (1ULL << PIN_SELECT),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf_3);
    gpio_config_t io_conf_4 = {
        .pin_bit_mask = (1ULL << PIN_BACK),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf_4);
    gpio_config_t io_conf_5 = {
        .pin_bit_mask = (1ULL << PIN_QUEUE),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf_5);
}

void io_task(void *arg) {
    int flag_down = false, flag_up = false, flag_select = false, flag_queue = false, flag_vol_down = false, flag_vol_up = false, flag_back = false;
    int ticks = 0, ticks_2 = 0, ticks_vol_down = 0, ticks_vol_up = 0, ticks_back = 0;
    const int TICK_COUNT = 10;
    while(1) {
        int level = gpio_get_level(PIN_SCROLL_DOWN);
        // SCROLLING
        if (level == 0) {
            if (flag_down == false || ticks > TICK_COUNT) io.d_scroll = -1;
            flag_down = true;
            ticks++;
        } else {
            flag_down = false;
            ticks = 0;
        }
        level = gpio_get_level(PIN_SCROLL_UP);
        if (level == 0) {
            if(flag_up == false || ticks_2 > TICK_COUNT) io.d_scroll = 1;
            flag_up = true;
            ticks_2++;
        } else {
            flag_up = false;
            ticks_2 = 0;
        }
        // SELECT
        level = gpio_get_level(PIN_SELECT);
        if (level == 0) {
            if(flag_select == false) io.select = 1;
            flag_select = true;
        } else {
            flag_select = false;
        }

        // QUEUE
        level = gpio_get_level(PIN_QUEUE);
        if (level == 0) {
            if(flag_queue == false) io.queue = 1;
            flag_queue = true;
        } else {
            flag_queue = false;
        }

        // VOLUME
        level = gpio_get_level(PIN_VOL_DOWN);
        if (level == 0) {
            if (flag_vol_down == false || ticks_vol_down > TICK_COUNT) io.d_vol = -1;
            flag_vol_down = true;
            ticks_vol_down++;
        } else {
            flag_vol_down = false;
            ticks_vol_down = 0;
        }
        level = gpio_get_level(PIN_VOL_UP);
        if (level == 0) {
            if(flag_vol_up == false || ticks_vol_up > TICK_COUNT) io.d_vol = 1;
            flag_vol_up = true;
            ticks_vol_up++;
        } else {
            flag_vol_up = false;
            ticks_vol_up = 0;
        }

        level = gpio_get_level(PIN_BACK);
        if (level == 0) {
            if(flag_back == false || ticks_back > TICK_COUNT) io.back = 1;
            flag_back = true;
            ticks_back++;
        } else {
            flag_back = false;
            ticks_back = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(33));
    }
}

int8_t io_scroll() {
    int8_t tmp = io.d_scroll;
    io.d_scroll = 0;
    return tmp;
}

int8_t io_select() {
    int8_t tmp = io.select;
    io.select = 0;
    return tmp;
}

int8_t io_queue() {
    int8_t tmp = io.queue;
    io.queue = 0;
    return tmp;
}

int8_t io_volume() {
    int8_t tmp = io.d_vol;
    io.d_vol = 0;
    return tmp;
}

int8_t io_back() {
    int8_t tmp = io.back;
    io.back = 0;
    return tmp;
}

void init_io() {
    init_gpio();
    xTaskCreatePinnedToCore(
        io_task, "io_task", 1400, NULL, 4, NULL, 0
    );
}