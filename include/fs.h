#ifndef FS_H
#define FS_H

#include <dirent.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <esp_log.h>

#include "driver/sdspi_host.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "sdmmc_cmd.h"
#include "esp_vfs_fat.h"
#include "pins.h"
#include "util.h"
#include "esp_timer.h"

#define MOUNT_POINT "/music"

typedef struct MetaData {
    char track_title[64];
    char track_artist[64];
    uint16_t track_num;
    uint32_t total_bytes;
    uint32_t wav_rate;
    uint16_t wav_channels;
} MetaData;

typedef struct FS {
    char *path;
    char *sub_path;
    size_t capacity;
    size_t len;
    struct FS **children;
    struct FS *parent;
    struct MetaData *meta_data;
} FS;

extern struct FS *fs;

#include <stdio.h>
#include <string.h>

typedef struct {
    char title[31];
    char artist[31];
    char album[31];
} mp3_meta_t;

void mount_sd_card(void);

bool read_id3v2(const char *filepath, mp3_meta_t *meta);
struct FS *fs_new(char *path, struct FS* parent, size_t capacity, struct MetaData *meta_data);
void _fs_add_child(struct FS *fs, struct FS *child);
void print_fs(struct FS *fs);

void sort_fs(struct FS *fs);
struct FS *copy_fs(struct FS *fs);

void init_fs(void);


#endif // FS_H