#ifndef QUEUE_RENDER_H
#define QUEUE_RENDER_H

#include "lvgl.h"
#include "fs_queue.h"
#include "state.h"
#include "screen.h"

#define QUEUE_TEXT_HEIGHT 15

typedef struct Queue_Graphic {
    lv_obj_t *bg;
} Queue_Graphic;

static struct Queue_Graphic queue_graphic;

void update_queue_graphic(lv_obj_t *scr);
void render_queue_graphic(lv_obj_t *scr);
void queue_task(void *arg);

#endif // QUEUE_RENDER_H