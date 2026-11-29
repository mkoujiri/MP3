#ifndef FOOTER_H
#define FOOTER_H

#include "lvgl.h"
#include "audio.h"
#include "fs.h"
#include "fs_queue.h"

#define FOOTER_HEIGHT 20


typedef struct Footer {
    lv_subject_t *title_album;
    char title_buff[64];

    lv_subject_t *progress_bar_width;
    lv_obj_t *inner_rect;
} Footer;

extern struct Footer footer;

void init_footer_graphic();
// void clear_footer_graphic();
void render_footer_graphic(lv_obj_t *scr);
void update_footer_graphic(lv_obj_t *scr);

#endif // FOOTER_H