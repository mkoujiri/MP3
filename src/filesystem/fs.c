#include "fs.h"

#define TAG "FS"

struct FS *fs;

void mount_sd_card() {
    printf("Mounting SD card to %s...\n", MOUNT_POINT);

    spi_bus_config_t bus_config = {
        .miso_io_num = PIN_MISO,
        .mosi_io_num = PIN_MOSI,
        .sclk_io_num = PIN_SCLK,
        .quadhd_io_num = -1,
        .quadwp_io_num = -1,
        .max_transfer_sz = 4000,
    };

    gpio_set_pull_mode(PIN_MISO, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(PIN_MOSI, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(PIN_CS0, GPIO_PULLUP_ONLY);

    esp_err_t ret = spi_bus_initialize(SPI3_HOST, &bus_config, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        printf("SPI bus init failed: %s\n", esp_err_to_name(ret));
        return;
    }

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI3_HOST;
    host.max_freq_khz = 20000; // Raise back to 10 MHz once mounted (or keep 400 if wires are long)

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = PIN_CS0;
    slot_config.host_id = host.slot;

    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024
    };

    sdmmc_card_t *card;
    ret = esp_vfs_fat_sdspi_mount(MOUNT_POINT, &host, &slot_config, &mount_config, &card);
    if (ret != ESP_OK) {
        printf("Failed to mount filesystem: %s\n", esp_err_to_name(ret));
        return;
    }
    printf("Filesystem mounted! Listing files in %s:\n", MOUNT_POINT);
}


// Decode 28-bit synchsafe integer (4 bytes, 7 bits each)
static uint32_t read_synchsafe(const uint8_t *b) {
    return ((uint32_t)(b[0] & 0x7F) << 21) |
           ((uint32_t)(b[1] & 0x7F) << 14) |
           ((uint32_t)(b[2] & 0x7F) << 7)  |
           ((uint32_t)(b[3] & 0x7F));
}

// Decode standard 32-bit big-endian integer
static uint32_t read_be32(const uint8_t *b) {
    return ((uint32_t)b[0] << 24) |
           ((uint32_t)b[1] << 16) |
           ((uint32_t)b[2] << 8)  |
           ((uint32_t)b[3]);
}

// Extract text frame payload (handles ASCII/UTF-8 and basic UTF-16 LE/BE)
static void extract_text_frame(FILE *f, uint32_t frame_size, char *out, size_t max_len) {
    if (frame_size <= 1 || max_len == 0) return;

    uint8_t encoding = 0;
    if (fread(&encoding, 1, 1, f) != 1) return;
    uint32_t text_bytes = frame_size - 1;

    if (encoding == 0 || encoding == 3) {
        // ISO-8859-1 (0) or UTF-8 (3)
        size_t to_read = (text_bytes < max_len - 1) ? text_bytes : (max_len - 1);
        size_t n = fread(out, 1, to_read, f);
        out[n] = '\0';
        if (text_bytes > to_read) {
            fseek(f, text_bytes - to_read, SEEK_CUR);
        }
    } else if (encoding == 1 || encoding == 2) {
        // UTF-16 with BOM (1) or UTF-16BE (2)
        uint8_t bom[2] = {0};
        bool big_endian = (encoding == 2);
        if (encoding == 1 && text_bytes >= 2) {
            fread(bom, 1, 2, f);
            text_bytes -= 2;
            if (bom[0] == 0xFF && bom[1] == 0xFE) big_endian = false;
            else if (bom[0] == 0xFE && bom[1] == 0xFF) big_endian = true;
        }

        size_t out_idx = 0;
        uint32_t consumed = 0;
        while (consumed + 1 < text_bytes && out_idx < max_len - 1) {
            uint8_t pair[2];
            if (fread(pair, 1, 2, f) != 2) break;
            consumed += 2;
            uint16_t ch = big_endian ? ((pair[0] << 8) | pair[1]) : ((pair[1] << 8) | pair[0]);
            if (ch == 0) break; // Null terminator
            out[out_idx++] = (ch < 0x80) ? (char)ch : '?'; // Keep ASCII-safe characters
        }
        out[out_idx] = '\0';
        if (text_bytes > consumed) {
            fseek(f, text_bytes - consumed, SEEK_CUR);
        }
    } else {
        fseek(f, text_bytes, SEEK_CUR);
    }
}

static size_t get_audio_data_size(FILE *fp) {
    long start_pos = ftell(fp);
    fseek(fp, 0, SEEK_END);
    long end_pos = ftell(fp);
    fseek(fp, start_pos, SEEK_SET); // Rewind back to start of audio frames
    return (end_pos > start_pos) ? (size_t)(end_pos - start_pos) : 1;
}

// Little-endian 32-bit RIFF/WAV chunk tags
#define TAG_RIFF 0x46464952  // "RIFF"
#define TAG_WAVE 0x45564157  // "WAVE"
#define TAG_FMT  0x20746D66  // "fmt "
#define TAG_DATA 0x61746164  // "data"
#define TAG_LIST 0x5453494C  // "LIST"
#define TAG_INFO 0x4F464E49  // "INFO"
#define TAG_INAM 0x4D414E49  // "INAM" (Track Title)
#define TAG_IART 0x54524149  // "IART" (Artist Name)
#define TAG_ITRK 0x4B525449  // "ITRK" (Track Number - used by FFmpeg, Windows, Picard)
#define TAG_IPRT 0x54525049  // "IPRT" (Part/Track Number - used by TagLib/other taggers)

// Helper: Safely read a null-terminated INFO text field and advance past any odd-byte padding
static void read_wav_info_field(FILE *fp, uint32_t sub_size, char *dst, size_t dst_max) {
    if (dst && dst_max > 0) {
        memset(dst, 0, dst_max);
        size_t to_read = (sub_size < dst_max - 1) ? sub_size : (dst_max - 1);
        fread(dst, 1, to_read, fp);
        if (sub_size > to_read) {
            fseek(fp, sub_size - to_read, SEEK_CUR);
        }
    } else {
        fseek(fp, sub_size, SEEK_CUR);
    }

    // RIFF sub-chunks are padded to an even byte boundary
    if (sub_size % 2 != 0) {
        fseek(fp, 1, SEEK_CUR);
    }
}


static bool parse_wav_header(FILE *fp, uint32_t *sample_rate, uint16_t *channels, uint32_t *data_bytes,
                             char title_out[], size_t title_max, char artist_out[], size_t artist_max,
                             uint16_t *track_num_out) {
    uint32_t chunk_id = 0;
    uint32_t chunk_size = 0;

    if (title_out && title_max > 0) memset(title_out, 0, title_max);
    if (artist_out && artist_max > 0) memset(artist_out, 0, artist_max);
    if (track_num_out) *track_num_out = 0; // Default to 0 if no track tag exists

    // 1. Verify "RIFF" + file size + "WAVE"
    if (fread(&chunk_id, 4, 1, fp) != 1 || chunk_id != TAG_RIFF) return false;
    fseek(fp, 4, SEEK_CUR);
    if (fread(&chunk_id, 4, 1, fp) != 1 || chunk_id != TAG_WAVE) return false;

    bool found_fmt = false;
    bool found_data = false;
    long data_offset = 0;

    // 2. Scan all chunks (checks both before and after "data" for LIST/INFO metadata)
    while (fread(&chunk_id, 4, 1, fp) == 1 && fread(&chunk_size, 4, 1, fp) == 1) {
        if (chunk_id == TAG_FMT) {
            uint16_t audio_format = 0;
            uint16_t bits_per_sample = 0;
            fread(&audio_format, 2, 1, fp);
            fread(channels, 2, 1, fp);
            fread(sample_rate, 4, 1, fp);
            fseek(fp, 6, SEEK_CUR);
            fread(&bits_per_sample, 2, 1, fp);

            if (chunk_size > 16) {
                fseek(fp, chunk_size - 16, SEEK_CUR);
            }
            if (audio_format != 1 || bits_per_sample != 16) {
                return false;
            }
            found_fmt = true;

        } else if (chunk_id == TAG_DATA) {
            *data_bytes = chunk_size;
            data_offset = ftell(fp);
            found_data = true;

            // Fast-path: Check the last 512 bytes of the file for a trailing LIST/INFO tag
            // instead of walking 50 MB of FAT32 clusters with SEEK_CUR
            fseek(fp, 0, SEEK_END);
            long file_end = ftell(fp);
            long tail_start = (file_end - data_offset > 512) ? (file_end - 512) : (data_offset + (long)chunk_size);
            if (tail_start < file_end) {
                fseek(fp, tail_start, SEEK_SET);
                uint8_t tail_buf[512];
                size_t n = fread(tail_buf, 1, file_end - tail_start, fp);
                for (size_t k = 0; k + 12 <= n; k++) {
                    if (memcmp(&tail_buf[k], "LIST", 4) == 0 && memcmp(&tail_buf[k + 8], "INFO", 4) == 0) {
                        fseek(fp, tail_start + k, SEEK_SET);
                        break;
                    }
                }
            }
            if (ftell(fp) == file_end) break; // No trailing metadata; exit loop immediately!

        } else if (chunk_id == TAG_LIST && chunk_size >= 4) {
            uint32_t list_type = 0;
            fread(&list_type, 4, 1, fp);
            uint32_t bytes_left = chunk_size - 4;

            if (list_type == TAG_INFO) {
                while (bytes_left >= 8) {
                    uint32_t sub_id = 0;
                    uint32_t sub_size = 0;
                    if (fread(&sub_id, 4, 1, fp) != 1 || fread(&sub_size, 4, 1, fp) != 1) break;
                    bytes_left -= 8;

                    if (sub_size > bytes_left) break;

                    if (sub_id == TAG_INAM) {
                        read_wav_info_field(fp, sub_size, title_out, title_max);
                    } else if (sub_id == TAG_IART) {
                        read_wav_info_field(fp, sub_size, artist_out, artist_max);
                    } else if (sub_id == TAG_ITRK || sub_id == TAG_IPRT) {
                        char track_buf[16];
                        read_wav_info_field(fp, sub_size, track_buf, sizeof(track_buf));
                        if (track_num_out && track_buf[0] != '\0') {
                            *track_num_out = atoi(track_buf); // Handles "5", "05", and "5/12"
                        }
                    } else {
                        read_wav_info_field(fp, sub_size, NULL, 0);
                    }

                    uint32_t consumed = sub_size + (sub_size % 2);
                    bytes_left = (bytes_left >= consumed) ? (bytes_left - consumed) : 0;
                }
                if (bytes_left > 0) fseek(fp, bytes_left, SEEK_CUR);
            } else {
                fseek(fp, bytes_left, SEEK_CUR);
            }
            if (chunk_size % 2 != 0) fseek(fp, 1, SEEK_CUR);

        } else {
            // Skip any other unknown chunks
            uint32_t skip = chunk_size + (chunk_size % 2);
            fseek(fp, skip, SEEK_CUR);
        }
    }

    if (!found_fmt || !found_data) return false;

    // 3. Rewind file pointer back to the exact start of the PCM audio samples
    fseek(fp, data_offset, SEEK_SET);
    return true;
}


bool read_id3v2(const char *filepath, mp3_meta_t *meta) {
    memset(meta, 0, sizeof(mp3_meta_t));
    FILE *f = fopen(filepath, "rb");
    if (!f) return false;

    uint8_t header[10];
    if (fread(header, 1, 10, f) != 10 || memcmp(header, "ID3", 3) != 0) {
        fclose(f);
        return false; // No ID3v2 tag found
    }

    uint8_t ver_major = header[3]; // 3 = ID3v2.3, 4 = ID3v2.4
    uint8_t flags     = header[5];
    uint32_t tag_size = read_synchsafe(&header[6]);

    if (ver_major != 3 && ver_major != 4) {
        fclose(f);
        return false; // ID3v2.2 uses 3-byte frame IDs (rare today)
    }

    // Skip optional Extended Header (bit 6 of flags)
    if (flags & 0x40) {
        uint8_t ext_hdr[4];
        if (fread(ext_hdr, 1, 4, f) != 4) { fclose(f); return false; }
        uint32_t ext_size = (ver_major == 4) ? read_synchsafe(ext_hdr) : read_be32(ext_hdr);
        // In v2.3, ext_size excludes the 4 size bytes; in v2.4, it includes them
        uint32_t skip = (ver_major == 4) ? (ext_size - 4) : ext_size;
        fseek(f, skip, SEEK_CUR);
    }

    uint32_t end_pos = 10 + tag_size;
    bool found_any = false;

    while ((uint32_t)ftell(f) + 10 <= end_pos) {
        uint8_t frame_hdr[10];
        if (fread(frame_hdr, 1, 10, f) != 10) break;

        // Padding reached (zeros before audio frames begin)
        if (frame_hdr[0] == 0) break;

        uint32_t frame_size = (ver_major == 4) ? read_synchsafe(&frame_hdr[4]) : read_be32(&frame_hdr[4]);
        if (frame_size == 0 || (uint32_t)ftell(f) + frame_size > end_pos) break;

        if (memcmp(frame_hdr, "TIT2", 4) == 0) {
            extract_text_frame(f, frame_size, meta->title, sizeof(meta->title));
            found_any = true;
        } else if (memcmp(frame_hdr, "TALB", 4) == 0) {
            extract_text_frame(f, frame_size, meta->album, sizeof(meta->album));
            found_any = true;
        } else if (memcmp(frame_hdr, "TPE1", 4) == 0) {
            extract_text_frame(f, frame_size, meta->artist, sizeof(meta->artist));
            found_any = true;
        } else {
            // Skip APIC (album art) or other frames without reading into RAM
            fseek(f, frame_size, SEEK_CUR);
        }

        // Stop early once we have all three fields
        if (meta->title[0] && meta->album[0] && meta->artist[0]) break;
    }

    fclose(f);
    return found_any;
}

void read_meta_data(char *path, struct MetaData *meta_data) {
    FILE *fp = fopen(path, "rb");
    if(!fp) {
        ESP_LOGE(TAG, "Failed to open file for metadata extraction %s", path);
    }
    if(has_extension(path, ".wav")) {
        parse_wav_header(fp, &meta_data->wav_rate, &meta_data->wav_channels,
                             &meta_data->total_bytes, meta_data->track_title, 64, 
                             meta_data->track_artist, 64, &meta_data->track_num);
    } else if(has_extension(path, ".mp3")) {

    } else {
        ESP_LOGE(TAG, "Unsupported format on file: %s\n", path);
    }
    fclose(fp);
}

typedef struct dirent_array {
    struct dirent *dirents;
    uint32_t len;
} dirent_array;

struct dirent_array read_dir(const char *path) {
    DIR *dir = opendir(path);
    uint32_t size  = 8;
    uint32_t count = 0;
    struct dirent *entries = malloc(size * sizeof(struct dirent));
    if (dir != NULL) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != NULL) {
            if(ent->d_name[0] == '.') {
                continue;
            }
            if(count == size) {
                size = size * 2;
                entries = realloc(entries, size * sizeof(struct dirent));
            }
            memcpy(&entries[count], ent, sizeof(struct dirent));
            count++;
        }
        closedir(dir);
    }
    struct dirent_array x = {
        .dirents = entries,
        .len = count
    };
    return x;
}

struct FS *read_fs(struct FS *node, const char *path) {
    struct dirent_array entries = read_dir(path);
    node = fs_new((char *)path, node, entries.len, nullptr);
    for(uint32_t i = 0; i < entries.len; i++) {
        if(strcmp(entries.dirents[i].d_name,".")==0 && strcmp(entries.dirents[i].d_name,"..")==0) {
            continue;
        }
        char *const_path = (char*)malloc(1024 * sizeof(char));
        snprintf(const_path, 1024, "%s/%s",path,entries.dirents[i].d_name);
        if(entries.dirents[i].d_type == DT_DIR) {
            read_fs(node, const_path);
        } else if(entries.dirents[i].d_type == DT_REG) {
            // file found
            if(has_extension(const_path, ".jpg")) continue;
            struct MetaData *meta_data = (struct MetaData*)heap_caps_malloc(sizeof(struct MetaData), MALLOC_CAP_SPIRAM);
            read_meta_data(const_path, meta_data);
            fs_new(const_path, node, 0, meta_data);

            // read metadata
        }
        free(const_path);
    }
    // sort_fs(node);
    return node;
}



void _fs_add_child(struct FS *fs, struct FS *child) {
    if(child->len == 0 && child->meta_data != nullptr && strlen(child->meta_data->track_title) != 0) {
        fs->children[child->meta_data->track_num-1] = child;
    } else {
        fs->children[fs->len] = child;
    }
    fs->len++;
    if(fs->len > fs->capacity) {
        ESP_LOGE("FS", "File System capacity (%ld) exceeded", fs->capacity);
    }
}

struct FS *fs_new(char *path, struct FS* parent, size_t capacity, struct MetaData *meta_data) {
    struct FS *new_fs = heap_caps_malloc(sizeof(struct FS), MALLOC_CAP_SPIRAM);
    if(new_fs == NULL) {
        printf("MAJOR ERROR\n");
    }
    new_fs->path = heap_caps_malloc(strlen(path)+1, MALLOC_CAP_SPIRAM);
    if(new_fs->path == NULL) {
        printf("MAJOR ERROR\n");
    }
    strcpy(new_fs->path, path);
    char *walker = path;
    char *last_slash = nullptr;
    while(*walker != '\0') {
        if(*walker == '/') last_slash = walker;
        walker++;
    }
    size_t sub_path_n = (walker - last_slash) + 1;
    new_fs->sub_path = (char *)heap_caps_malloc(sub_path_n * sizeof(char), MALLOC_CAP_SPIRAM);
    strcpy(new_fs->sub_path, last_slash+1);
    new_fs->parent = parent;
    new_fs->len = 0;
    new_fs->capacity = capacity;
    new_fs->meta_data = meta_data;
    if(capacity > 0) {
        new_fs->children = (struct FS **)heap_caps_malloc(sizeof(struct FS *)*capacity, MALLOC_CAP_SPIRAM);
    }

    if(parent != nullptr) {
        _fs_add_child(parent, new_fs);
    }
    return new_fs;
}

void print_fs(struct FS *fs) {
    printf("Location: %s\n", fs->path);
    for(uint32_t i = 0; i < fs->len; i++) {
        print_fs(fs->children[i]);
    }
    return;
}

void print_file_contents(struct FS *fs) {
    if(fs->children != nullptr) return;

    printf("Printing file contents of %s\n", fs->path);
    FILE *file = fopen(fs->path, "r");
    if(file == NULL) {
        printf("Failed to read file\n");
    }
    char line[255]; 
    while(fgets(line, sizeof(line), file) != NULL) {
        printf("%s", line);
    }
    fclose(file);
}

int _cmp_fs(const void *a, const void *b) {
    struct FS *x = *(struct FS**)a;
    struct FS *y = *(struct FS**)b;

    if(x->meta_data == nullptr) {
        return strcmp(x->path, y->path);
    }
    if(x->meta_data->track_num < y->meta_data->track_num)
        return -1;
    if(x->meta_data->track_num > y->meta_data->track_num)
        return 1;
    return 0;
}

void sort_fs(struct FS* fs){
    printf("%s\n",fs->path);
    if(fs->len != 0)
        qsort(fs->children, fs->len, sizeof(struct FS *), _cmp_fs);
}

struct FS *copy_fs(struct FS *fs) {
    // Intentionally do not pass parent to avoid duplication
    // new head
    struct FS *fs_copy = fs_new(fs->path, nullptr, fs->capacity, fs->meta_data);
    for(size_t i = 0; i < fs->len; i++) {
        fs_new(fs->children[i]->path, fs_copy, fs->children[i]->capacity, fs->children[i]->meta_data);
    }
    return fs_copy;
}

void init_fs(void) {

    mount_sd_card();

    ESP_LOGI(TAG, "Reading file system\n");
    int time = esp_timer_get_time();
    fs = read_fs(nullptr, MOUNT_POINT);
    ESP_LOGI(TAG, "Done reading file system, took %d\n", esp_timer_get_time() - time);
    ESP_LOGI(TAG, "Free Internal RAM: %u bytes | Free PSRAM: %u bytes",
         heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
         heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

}