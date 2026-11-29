// #include "esp_crt_bundle.h"
#include "wifi.h"

#define WIFI_SSID      "Oujiri8"
#define WIFI_PASS      "tasoma37"
#define MAX_RETRY      5
#define CHUNK_SIZE 2048

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static const char *TAG = "wifi_station";
static EventGroupHandle_t s_wifi_event_group;

static int s_retry_num = 0;


void wifi_init_sta(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT, pdFALSE, pdFALSE, portMAX_DELAY);
}

static void event_handler(void* arg, esp_event_base_t event_base,
                          int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < MAX_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "Retrying connection...");
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

/* Event handler processes incoming response chunks */
esp_err_t _http_event_handler(esp_http_client_event_t *evt) {
    static int output_len;
    switch (evt->event_id) {
        case HTTP_EVENT_ON_DATA:
            // if (!esp_http_client_is_chunked_response(evt->client)) {
                // ESP_LOGI(TAG, "Chunk received (%d bytes): %.*s",
                //          evt->data_len, evt->data_len, (char*)evt->data);
            // }
            if (!esp_http_client_is_chunked_response(evt->client)) {
                if (evt->user_data) {
                    // Prevent buffer overflow
                    int copy_len = evt->data_len;
                    if (output_len + copy_len >= 2048) {
                        copy_len = 2048 - output_len - 1;
                    }
                    if (copy_len > 0) {
                        memcpy((char *)evt->user_data + output_len, evt->data, copy_len);
                        output_len += copy_len;
                    }
                }
            }
            break;
        case HTTP_EVENT_ON_FINISH:
            if (evt->user_data) {
                // Null-terminate the buffer so cJSON treats it as a valid C-string
                ((char *)evt->user_data)[output_len] = '\0';
            }
            output_len = 0; // Reset for future requests
            break;
        case HTTP_EVENT_ERROR:
            ESP_LOGE(TAG, "HTTP_EVENT_ERROR");
            break;
        default:
            break;
    }
    return ESP_OK;
}

void http_download_song(char *path) {
    char *song_path = url_encode(path);
    char *str_buf = (char*)malloc(512*sizeof(char));
    sprintf(str_buf,"https://esp32.matthew-oujiri.dev/stream/%s", song_path);
    printf("Going to URL %s\n",str_buf);
    free(song_path);
    esp_http_client_config_t config = {
        .url = str_buf,
        .method = HTTP_METHOD_GET,
        .event_handler = _http_event_handler,
        .timeout_ms = 5000,
        .buffer_size = 8192,
        .buffer_size_tx = 2048,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
     // 1. Open the connection (0 = no request body for GET)
    esp_err_t err = esp_http_client_open(client, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open HTTP connection: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        vTaskDelete(NULL);
        return;
    }

    // 2. Fetch response headers and total file size
    int64_t content_length = esp_http_client_fetch_headers(client);
    int status_code = esp_http_client_get_status_code(client);
    ESP_LOGI(TAG, "HTTP Status = %d, File Size = %" PRId64 " bytes", status_code, content_length);

    if (status_code == 200) {
        sprintf(str_buf, "/music/%s",path);
        if(!create_parent_dirs(str_buf)) {
            // ESP_LOGE(TAG, "failed to create parent dirs");
        }

        FILE *f = fopen(str_buf, "wb");
        if (f == NULL) {
            ESP_LOGE(TAG, "Failed to open file for writing: %s, errno=%d (%s)", str_buf,errno, strerror(errno));
            esp_http_client_close(client);
            esp_http_client_cleanup(client);
            return;
        }
        uint8_t *buffer = (uint8_t*)heap_caps_malloc(content_length, MALLOC_CAP_SPIRAM);
        if (buffer != NULL) {
            int total_read = 0;
            int data_read = 0;

            int count = 0;
            // 3. Pull file data in 2KB chunks until EOF (0) or error (< 0)
            while ((data_read = esp_http_client_read(client, (char *)buffer, CHUNK_SIZE)) > 0) {
                total_read += data_read;
                
                if(count++ % 10 == 0) {
                    ESP_LOGI(TAG,"Percent Complete: %.2f%%",total_read/(float)content_length*100);
                }
            }

            if(total_read == content_length) {
                size_t written = fwrite(buffer, sizeof(uint8_t), total_read, f);
                if (written != total_read) {
                    ESP_LOGE(TAG, "Write error! Expected %d bytes, wrote %d", data_read, (int)written);
                }
                fflush(f);
                fclose(f);
            }

            if (data_read < 0) {
                ESP_LOGE(TAG, "Error occurred while reading stream");
            } else {
                ESP_LOGI(TAG, "Finished reading complete file (%d bytes)", content_length);
            }

            free(buffer);
        } else {
            ESP_LOGE(TAG, "Failed to allocate %d byte buffer", CHUNK_SIZE);
        }
    }

    // 4. Close connection and free resources
    free(path);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
}

void http_discover(struct FS **fs) {
    char *response_buffer = calloc(1, 2048);
    if(response_buffer == nullptr) {
        ESP_LOGE(TAG, "Failed to allocate HTTP response buffer");
        return;
    }

    ESP_LOGI(TAG, "test");
    esp_http_client_config_t config = {
        .url = "https://esp32.matthew-oujiri.dev/discover",
        .method = HTTP_METHOD_GET,
        .event_handler = _http_event_handler,
        .timeout_ms = 5000,
        .user_data = response_buffer
    };

    ESP_LOGI(TAG, "test2");
    esp_http_client_handle_t client = esp_http_client_init(&config);
     // 1. Open the connection (0 = no request body for GET)
    esp_err_t err = esp_http_client_perform(client);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open HTTP connection: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "test3");

    // 2. Fetch response headers and total file size
    int status_code = esp_http_client_get_status_code(client);
    if(status_code == 200) {
        ESP_LOGI(TAG,"Great %s", response_buffer);
        cJSON *root = cJSON_Parse(response_buffer);
        cJSON *paths = cJSON_GetObjectItem(root, "paths");
        cJSON *item = NULL;
        *fs = fs_new("/music", nullptr, cJSON_GetArraySize(paths), nullptr);
        int16_t i = 0;
        cJSON_ArrayForEach(item, paths) {
            char *json_path = item->valuestring;
            cJSON *json_item = cJSON_GetObjectItem(root, json_path);
            cJSON *file_item = NULL;

            struct FS *node = fs_new(item->valuestring, *fs, cJSON_GetArraySize(json_item), nullptr);

            i++;
            printf("here 2\n");

            uint16_t j = 0;
            cJSON_ArrayForEach(file_item, json_item) {
                printf("%d %d\n",i,j);
                // printf("%s\n", file_item->valuestring);
                fs_new(file_item->valuestring, node, 0, nullptr);
                j++;
            }
        }
        cJSON_Delete(root);

    } else {
        ESP_LOGI(TAG, "Failed %d", status_code);
    }
    esp_http_client_cleanup(client);
}

void _download_fs(struct FS *_fs) {
    for(int16_t i = 0; i < _fs->len; i++) {
        struct FS *dir = _fs->children[i];
        for(int16_t j = 0; j < dir->len; j++) {
            char *path_buffer = malloc(sizeof(char) * 1024);
            struct FS *song = dir->children[j];
            sprintf(path_buffer, "%s/%s",dir->path,song->path);
            printf("downloading file: %s\n", path_buffer);
            http_download_song(path_buffer);
        }
        ESP_LOGI(TAG, "Done with dir: %s",dir->path);
    }
    ESP_LOGI(TAG, "Done downloading FS");
    fs = _fs;
}

void _update_library_task(void *pvParameters) {
    struct FS *fs;
    http_discover(&fs);
    // print_fs(fs);
    _download_fs(fs);

    vTaskDelete(NULL);
}

void update_library(void) {
    xTaskCreate(&_update_library_task, "update_library task", 8192, NULL, 5, NULL);
}