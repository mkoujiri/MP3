#include "footer.h"

struct Footer footer;

void init_footer_graphic() {
    footer.title_album = nullptr;
    footer.progress_bar_width = nullptr;
    footer.inner_rect = nullptr;
}

void render_footer_graphic(lv_obj_t *scr) {
    lv_obj_t *footer_bg = lv_obj_create(scr);
    lv_obj_remove_style_all(footer_bg); // Strip default borders/padding
    lv_obj_set_pos(footer_bg, 0, 240-FOOTER_HEIGHT);
    lv_obj_set_size(footer_bg, 320, FOOTER_HEIGHT);
    
    lv_obj_set_style_bg_color(footer_bg, lv_color_hex(0x888888), 0);
    lv_obj_set_style_bg_opa(footer_bg, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(footer_bg, 8, LV_PART_MAIN);

    footer.progress_bar_width = lv_subject_create(LV_SUBJECT_TYPE_INT);
    lv_subject_set_int(footer.progress_bar_width, 50);

    lv_obj_t * outer_rect = lv_obj_create(footer_bg);
    lv_obj_set_height(outer_rect, FOOTER_HEIGHT);
    lv_obj_set_x(outer_rect, 240 - FOOTER_HEIGHT);
    lv_obj_set_width(outer_rect,102);
    lv_obj_set_style_radius(outer_rect, 8, 0);
    lv_obj_set_style_bg_color(outer_rect, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_style_border_width(outer_rect, 1, 1);

    footer.inner_rect = lv_obj_create(footer_bg);
    lv_obj_set_height(footer.inner_rect, 18);
    lv_obj_set_x(footer.inner_rect, 221);
    lv_obj_set_y(footer.inner_rect, 1);
    lv_obj_set_style_radius(footer.inner_rect, 8, 0);
    lv_obj_set_style_bg_color(footer.inner_rect, lv_palette_main(LV_PALETTE_BLUE), 0);
    lv_obj_set_style_border_width(footer.inner_rect, 0, 0);


    footer.title_album = lv_subject_create(LV_SUBJECT_TYPE_STRING);
    lv_subject_set_string_buffer_static(footer.title_album, footer.title_buff, NULL, sizeof(footer.title_buff));
    lv_subject_set_string(footer.title_album, "Nothing yet...");

    lv_obj_t *label = lv_label_create(footer_bg);
    lv_label_bind_text(label, footer.title_album, NULL);
    lv_obj_set_width(label,200);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    static lv_style_t style;
    lv_style_init(&style);
    lv_style_set_text_color(&style, lv_color_hex(0xFFFFFF)); // Set color to red
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
    lv_style_set_pad_left(&style, 4);
    lv_obj_add_style(label, &style, LV_PART_MAIN);
}

void update_footer_graphic(lv_obj_t *scr) {
    static int last_album = -1;
    static int last_song = -1;
    static int last_progress = -1;
    static FS *display_song = nullptr;
    // 1. Only update footer text when the track actually changes
    if (display_song != queue->fs) {
        char song_text[132];
        struct MetaData *meta_data = queue->fs->meta_data;
        snprintf(song_text, sizeof(song_text), "%s - %s", meta_data->track_title, meta_data->track_artist);
        lv_subject_set_string(footer.title_album, song_text);
    }

    // 2. Only redraw progress bar when pixel width changes
    int prog_width = (int)audio_setting.song_progress;
    if (prog_width != last_progress) {
        last_progress = prog_width;
        lv_obj_set_width(footer.inner_rect, prog_width);
    }
}