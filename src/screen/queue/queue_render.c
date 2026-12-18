#include "queue_render.h"

#define TAG "QUEUE_GRAPHIC"

void update_queue_graphic(lv_obj_t *scr) {
    static struct FS_Queue *_queue;
    static lv_obj_t **labels = nullptr;
    static size_t queue_size = 0;
    static bool rendered = false;
    static int16_t prev_selection = -1, current_selection = 0;
    if(queue_size != queue_len(queue) || _queue != queue) {
        _queue = queue;
        ESP_LOGI(TAG, "Redrawing queue graphic\n");
        // queue has been directly modified
        for (size_t i = 0; i < queue_size; i++) {
            lv_obj_del(labels[i]);
        }
        queue_size = queue_len(queue);
        labels = (lv_obj_t **)malloc(sizeof(struct lv_obj_t*) * queue_size);

        struct FS_Queue *queue_walker = queue;
        for(size_t i = 0; i < queue_size; i++) {
            // create labels for each song
            labels[i] = lv_label_create(queue_graphic.bg);
            if(strlen(queue_walker->fs->meta_data->track_title) != 0) {
                lv_label_set_text(labels[i], queue_walker->fs->meta_data->track_title);
            } else {
                lv_label_set_text(labels[i], queue_walker->fs->sub_path);
            }
            lv_obj_set_style_text_color(labels[i], lv_color_hex(0x550055), LV_PART_MAIN);
            lv_obj_set_pos(labels[i], 0, i * QUEUE_TEXT_HEIGHT);
            lv_obj_set_style_pad_all(labels[i], 2, LV_PART_MAIN);
            lv_obj_set_hidden(labels[i], true);
            queue_walker = queue_walker->next;
            rendered = false;
            prev_selection = -1;
        }
    }

    if(!rendered && current_state == VIEW_QUEUE) {
        rendered = true;
        for(size_t i = 0; i < queue_size; i++) {
            lv_obj_set_hidden(labels[i], false);
        }
        lv_obj_set_hidden(queue_graphic.bg, false);
    } else if(rendered && current_state == DEFAULT) {
        rendered = false;
        for(size_t i = 0; i < queue_size; i++) {
            lv_obj_set_hidden(labels[i], true);
        }
        lv_obj_set_hidden(queue_graphic.bg, true);
    }

    if(current_state == VIEW_QUEUE) {
        current_selection += io_scroll();
        current_selection = MIN(MAX(0, current_selection), queue_size-1);
        if(prev_selection != current_selection) {
            
            if(prev_selection >= 0)
                lv_obj_set_style_text_color(labels[prev_selection],
                                            lv_color_hex(0x000055), LV_PART_MAIN);
            lv_obj_set_style_text_color(labels[current_selection],
                                        lv_color_hex(0x00FF00), LV_PART_MAIN);
            prev_selection = current_selection;
        }

        if(io_back()) pop_queue(current_selection);
        if(io_select()) {
            for(size_t i = 0 ; i < current_selection; i++) {
                pop_queue(0);
            }
        }
    }
}

void render_queue_graphic(lv_obj_t *scr) {
    lv_obj_t *bg = lv_obj_create(scr);
    lv_obj_remove_style_all(bg);
    lv_obj_set_pos(bg, 100, 0);
    lv_obj_set_size(bg, 220, 220);

    lv_obj_set_style_bg_color(bg, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_style_bg_opa(bg, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(bg, 8, LV_PART_MAIN);
    lv_obj_set_style_border_width(bg, 1, 1);
    lv_obj_set_style_pad_all(bg, 4, LV_PART_MAIN);
    queue_graphic.bg = bg;
    lv_obj_set_hidden(bg, true);
}

void queue_task(void *arg) {
    while(1) {
        // TODO find way to extract this button press logic to function
        if(io_queue()) {
            if(current_state == VIEW_QUEUE) current_state = DEFAULT;
            else if(current_state == DEFAULT) current_state = VIEW_QUEUE;
        }
        
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}