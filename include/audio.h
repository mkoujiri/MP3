#ifndef AUDIO_H
#define AUDIO_H

#include <stdio.h>
#include <string.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <sys/param.h>

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdspi_host.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/ringbuf.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "fs.h"
#include "pins.h"
#include "fs_queue.h"
#include "io.h"

typedef struct AudioSetting {
    // TODO Remove these
    int current_album;
    int current_song;

    int volume_setting;
    float song_progress;
} AudioSetting;

extern struct AudioSetting audio_setting;

void start_audio(void);

#endif // AUDIO_H