#ifndef IO_H
#define IO_H

#include <unistd.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pins.h"

typedef struct IO {
    int8_t d_scroll;
    int8_t select;
    int8_t queue;
    int8_t d_vol;
    int8_t back;
} IO;

int8_t io_scroll();
int8_t io_select();
int8_t io_queue();
int8_t io_volume();
int8_t io_back();

void init_io();

#endif // IO_H