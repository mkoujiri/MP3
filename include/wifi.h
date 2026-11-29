#ifndef WIFI_H
#define WIFI_H

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "util.h"
#include "cJSON.h"
#include "audio.h"
#include "fs.h"
#include "esp_heap_caps.h"

typedef struct {
    char *song_path;
} Path;

void wifi_init_sta(void);
static void event_handler(void* arg, esp_event_base_t event_base,
                          int32_t event_id, void* event_data);
esp_err_t _http_event_handler(esp_http_client_event_t *evt);
void http_download_song(char *path);

void download_song(char *path);
void update_library(void);

#endif // WIFI_H_