#include "fs_render.h"

struct FS_Graphic fs_graphic;

void init_fs_graphic() {
    fs_graphic.fs_bg = nullptr;
    fs_graphic.dir_label = nullptr;
    fs_graphic.count = 0;

    fs_graphic.highlighted_entry = 0;

    fs_graphic.current_scroll = 0;
    fs_graphic.prev_scroll = -1;

    fs_graphic.rendered_fs = fs;
    fs_graphic.re_render = false;

    fs_graphic.pop_up = false;
}

void clear_fs_graphic() {
    // lv_obj_del(fs_graphic.fs_bg);
    for(size_t i = 0; i < fs_graphic.count; i++) {
        lv_obj_del(fs_graphic.dir_label[i]);
    }
    free(fs_graphic.dir_label);
}

void render_fs_graphic(lv_obj_t *scr) {
    printf("Drawing FS\n");
    fs_graphic.fs_bg = lv_obj_create(scr);
    lv_obj_remove_style_all(fs_graphic.fs_bg); // Strip default borders/padding
    lv_obj_set_pos(fs_graphic.fs_bg, 0, 0);
    lv_obj_set_size(fs_graphic.fs_bg, 320, 240-FOOTER_HEIGHT);

    static lv_style_t style;
    lv_style_init(&style);
    lv_style_set_text_color(&style, lv_color_hex(0xFF0000)); // Set color to red
    lv_style_set_pad_all(&style, 4);

    fs_graphic.dir_label = malloc(sizeof(struct lv_obj_t*) * (fs_graphic.rendered_fs->len + 2));

    if(fs_graphic.rendered_fs->len > 0 && fs_graphic.rendered_fs->children[0]->meta_data != nullptr) {
        // case for rendering album/playlist
        lv_obj_t *play = lv_label_create(fs_graphic.fs_bg);
        lv_label_set_text(play, "PLAY");

        lv_obj_set_pos(play, 0, 0);
        lv_obj_add_style(play, &style, LV_PART_MAIN);

        fs_graphic.dir_label[0] = play;
        
        fs_graphic.count = 1;
    } else {
        fs_graphic.count = 0;
    }

    // fs_graphic.rendered_fs = fs;
    for(size_t i = 0; i < fs_graphic.rendered_fs->len; i++) {
        lv_obj_t *dir_label = lv_label_create(fs_graphic.fs_bg);
        if(fs_graphic.rendered_fs->children[i]->meta_data != nullptr) {
            lv_label_set_text(dir_label, fs_graphic.rendered_fs->children[i]->meta_data->track_title);
        } else {
            lv_label_set_text(dir_label, fs_graphic.rendered_fs->children[i]->path);
        }
        lv_obj_set_pos(dir_label, 0,(fs_graphic.count)*FS_RENDER_TEXT_HEIGHT);
        lv_obj_add_style(dir_label, &style, LV_PART_MAIN);

        fs_graphic.dir_label[fs_graphic.count] = dir_label;
        fs_graphic.count++;
    }
    // free(sorted_rendered_fs);
    // render pop up ingredients

    fs_graphic.pop_up_labels = malloc(sizeof(struct lv_obj_t*) * 4);
    fs_graphic.pop_up_labels[0] = lv_obj_create(fs_graphic.fs_bg);
    lv_obj_remove_style_all(fs_graphic.pop_up_labels[0]); // Strip default borders/padding
    lv_obj_set_size(fs_graphic.pop_up_labels[0], 80,50);

    lv_obj_set_style_bg_color(fs_graphic.pop_up_labels[0], lv_color_hex(0x888888), 0);
    lv_obj_set_style_bg_opa(fs_graphic.pop_up_labels[0], LV_OPA_COVER, 0);
    lv_obj_set_style_radius(fs_graphic.pop_up_labels[0], 8, LV_PART_MAIN);

    fs_graphic.pop_up_labels[1] = lv_label_create(fs_graphic.pop_up_labels[0]);
    // lv_obj_remove_style_all(fs_graphic.pop_up_labels[1]); // Strip default borders/padding
    lv_label_set_text(fs_graphic.pop_up_labels[1], "PLAY");
    lv_obj_set_style_text_color(fs_graphic.pop_up_labels[1], lv_color_hex(0x00FF00), LV_PART_MAIN);

    fs_graphic.pop_up_labels[2] = lv_label_create(fs_graphic.pop_up_labels[0]);
    // lv_obj_remove_style_all(fs_graphic.pop_up_labels[2]); // Strip default borders/padding
    lv_label_set_text(fs_graphic.pop_up_labels[2], "SHUFFLE");
    lv_obj_set_style_text_color(fs_graphic.pop_up_labels[2], lv_color_hex(0xFF0000), LV_PART_MAIN);

    fs_graphic.pop_up_labels[3] = lv_label_create(fs_graphic.pop_up_labels[0]);
    // lv_obj_remove_style_all(fs_graphic.pop_up_labels[3]); // Strip default borders/padding
    lv_label_set_text(fs_graphic.pop_up_labels[3], "QUEUE");
    lv_obj_set_style_text_color(fs_graphic.pop_up_labels[3], lv_color_hex(0xFF0000), LV_PART_MAIN);

    for(size_t i = 0; i < 4; i++)
        lv_obj_set_hidden(fs_graphic.pop_up_labels[i], true);
}

void _update_pop_up(lv_obj_t *scr) {
    static bool pop_up_rendered = false;
    // static lv_obj_t *pop_up_bg = nullptr;
    // static lv_obj_t *play_text = nullptr;
    // static lv_obj_t *shuffle_text = nullptr;
    // static lv_obj_t *queue_text = nullptr;
    // create objects
    if (fs_graphic.pop_up && !pop_up_rendered) {
        int32_t x = lv_obj_get_x(fs_graphic.dir_label[fs_graphic.highlighted_entry]);
        int32_t y = lv_obj_get_y(fs_graphic.dir_label[fs_graphic.highlighted_entry]);

        for(size_t i = 0; i < 4; i++)
            lv_obj_set_hidden(fs_graphic.pop_up_labels[i], false);

        lv_obj_set_pos(fs_graphic.pop_up_labels[0], x+50, y);
        lv_obj_set_pos(fs_graphic.pop_up_labels[1], 0, 0);
        lv_obj_set_pos(fs_graphic.pop_up_labels[2], 0, 0+FS_RENDER_TEXT_HEIGHT);
        lv_obj_set_pos(fs_graphic.pop_up_labels[3], 0, 0+FS_RENDER_TEXT_HEIGHT*2);
        // lv_obj_t *play_text = lv_label_create(fs_graphic.dir_label[fs_graphic.highlighted_entry])
        pop_up_rendered = true;
    }
    if (!fs_graphic.pop_up && pop_up_rendered) {
        // de-render
        for(size_t i = 0; i < 4; i++)
            lv_obj_set_hidden(fs_graphic.pop_up_labels[i], true);
        pop_up_rendered = false;
    }

    // highlighting
    static int rendered_pop_up = 0;
    int target = fs_graphic.highlighted_pop_up;
    if (rendered_pop_up != target && 3 > 0) {
        if (rendered_pop_up >= 0 && rendered_pop_up < 3) {
            lv_obj_t *label = nullptr;
            if (rendered_pop_up == 0) label = fs_graphic.pop_up_labels[1];
            if (rendered_pop_up == 1) label = fs_graphic.pop_up_labels[2];
            if (rendered_pop_up == 2) label = fs_graphic.pop_up_labels[3];
            lv_obj_set_style_text_color(label,
                                        lv_color_hex(0xFF0000), LV_PART_MAIN);
        }
        if (target >= 0 && target < 3) {
            lv_obj_t *label = nullptr;
            if (target == 0) label = fs_graphic.pop_up_labels[1];
            if (target == 1) label = fs_graphic.pop_up_labels[2];
            if (target == 2) label = fs_graphic.pop_up_labels[3];
            lv_obj_set_style_text_color(label,
                                        lv_color_hex(0x00FF00), LV_PART_MAIN);
        }
        rendered_pop_up = target;
    }
}

void update_fs_graphic(lv_obj_t *scr) {
    // TODO maybe break this into methods?
    static int rendered_highlight = 0;

    // Safely un-highlight the exact label that was last painted green, then paint the new one
    int target = fs_graphic.highlighted_entry;
    if (rendered_highlight != target && fs_graphic.count > 0) {
        if (rendered_highlight >= 0 && rendered_highlight < (int)fs_graphic.count) {
            lv_obj_set_style_text_color(fs_graphic.dir_label[rendered_highlight],
                                        lv_color_hex(0xFF0000), LV_PART_MAIN);
        }
        if (target >= 0 && target < (int)fs_graphic.count) {
            lv_obj_set_style_text_color(fs_graphic.dir_label[target],
                                        lv_color_hex(0x00FF00), LV_PART_MAIN);
        }
        rendered_highlight = target;
    }

    if (fs_graphic.prev_scroll != fs_graphic.current_scroll) {
        fs_graphic.prev_scroll = fs_graphic.current_scroll;
        lv_obj_scroll_to_y(fs_graphic.fs_bg, fs_graphic.current_scroll * 20, LV_ANIM_ON);
    }

    if (fs_graphic.re_render) {
        fs_graphic.re_render = false;
        rendered_highlight = 0;
        clear_fs_graphic();
        render_fs_graphic(scr);
        lv_obj_set_style_text_color(fs_graphic.dir_label[rendered_highlight],
                                    lv_color_hex(0x00FF00), LV_PART_MAIN);
    }
    
    _update_pop_up(scr);

}

static void _select() {
    if(fs_graphic.rendered_fs->children[fs_graphic.highlighted_entry]->len != 0) {
        fs_graphic.rendered_fs = fs_graphic.rendered_fs->children[fs_graphic.highlighted_entry];
        fs_graphic.re_render = true;
        fs_graphic.highlighted_entry = 0;
        fs_graphic.current_scroll = 0;
    } else {
        // selecting song or SHUFFLE/PLAY button
        // printf("entry: %ld\n", fs_graphic.highlighted_entry);
        // if(fs_graphic.highlighted_entry == 0) {
            // printf("hit play button\n");
            //set(make_queue(fs_graphic.render_fs)
        if(fs_graphic.pop_up) {
            // here goes queue
            if(fs_graphic.highlighted_entry == 0) {
                if(fs_graphic.highlighted_pop_up == 0) {
                    // play
                    set_queue(make_ordered_queue(fs_graphic.rendered_fs));
                } else if(fs_graphic.highlighted_pop_up == 1) {
                    set_queue(make_shuffled_queue(fs_graphic.rendered_fs));
                    // shuffle
                } else if(fs_graphic.highlighted_pop_up == 2) {
                    // queue
                }
            } else {
                if(fs_graphic.highlighted_pop_up == 0) {
                    // play
                    set_queue_head(make_ordered_queue(fs_graphic.rendered_fs->children[fs_graphic.highlighted_entry-1]));
                } else if(fs_graphic.highlighted_pop_up == 1) {
                    // shuffle
                } else if(fs_graphic.highlighted_pop_up == 2) {
                    // queue
                }
            }
        }
        fs_graphic.pop_up = !fs_graphic.pop_up;
        // }
    }
}

static void _back() {
    if(fs_graphic.rendered_fs->parent != nullptr) {
        // not at top level
        fs_graphic.rendered_fs = fs_graphic.rendered_fs->parent;
        fs_graphic.re_render = true;
        fs_graphic.highlighted_entry = 0;
        fs_graphic.current_scroll = 0;
    }
}

void fs_task(void *arg) {
    // Configure the GPIO as an input with internal pull-up enabled
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PIN_SCROLL_DOWN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);
    gpio_config_t io_conf_2 = {
        .pin_bit_mask = (1ULL << PIN_SCROLL_UP),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf_2);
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

    int flag_down = false, flag_up = false, flag_select = false, flag_back = false;
    int ticks = 0, ticks_2 = 0;
    while(1) {
        int level = gpio_get_level(PIN_SCROLL_DOWN);
        if (level == 0) {
            if (flag_down == false || ticks > 5) {
                if (fs_graphic.pop_up) {
                    if (fs_graphic.highlighted_pop_up > 0) { fs_graphic.highlighted_pop_up--; }
                } else {
                    if (fs_graphic.highlighted_entry > 0) { fs_graphic.highlighted_entry--; }
                    if (fs_graphic.highlighted_entry < fs_graphic.current_scroll + 6 && fs_graphic.current_scroll > 0) { fs_graphic.current_scroll--; }
                }
            }
            flag_down = true;
            ticks++;
        } else {
            flag_down = false;
            ticks = 0;
        }
        level = gpio_get_level(PIN_SCROLL_UP);
        if (level == 0) {
            if(flag_up == false || ticks_2 > 5) {
                if (fs_graphic.pop_up) {
                    if (fs_graphic.highlighted_pop_up < 3) { fs_graphic.highlighted_pop_up++; }
                } else {
                    if (fs_graphic.highlighted_entry < fs_graphic.rendered_fs->len - 1) { fs_graphic.highlighted_entry++; }
                    if(fs_graphic.highlighted_entry > fs_graphic.current_scroll + 8) { fs_graphic.current_scroll++; }
                }
            }
            flag_up = true;
            ticks_2++;
        } else {
            flag_up = false;
            ticks_2 = 0;
        }
        level = gpio_get_level(PIN_SELECT);
        if (level == 0) {
            if(flag_select == false) _select();
            flag_select = true;
        } else {
            flag_select = false;
        }
        level = gpio_get_level(PIN_BACK);
        if (level == 0) {
            if(flag_back == false) _back();
            flag_back = true;
        } else {
            flag_back = false;
        }


        vTaskDelay(pdMS_TO_TICKS(50));
    }

}