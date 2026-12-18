#ifndef FS_RENDER_H
#define FS_RENDER_H

#include "lvgl.h"
#include "fs.h"
#include "footer.h"
#include "fs_queue.h"
#include "screen.h"
#include "io.h"

#define FS_RENDER_TEXT_HEIGHT 15

typedef struct FS_Graphic {
    lv_obj_t *fs_bg;
    lv_obj_t **dir_label;
    size_t count;

    int32_t highlighted_entry;

    size_t current_scroll;
    size_t prev_scroll;

    struct FS *rendered_fs;
    bool re_render;

    bool pop_up;
    int32_t highlighted_pop_up;
    lv_obj_t **pop_up_labels;
} FS_Graphic;

extern struct FS_Graphic fs_graphic;

void init_fs_graphic();
void clear_fs_graphic();
void render_fs_graphic(lv_obj_t *scr);
void update_fs_graphic(lv_obj_t *scr);

static void _select();
void fs_task(void *arg);


#endif // FS_RENDER_H