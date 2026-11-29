#include "audio.h"

#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

#define WM8960_I2C_ADDR     0x1A

// =========================================================================
// Audio & Ring Buffer Configuration
// =========================================================================
#define SAMPLE_RATE         44100
#define CHUNK_BYTES         1024                // 256 stereo 16-bit frames per I2S DMA write
#define RINGBUF_SIZE        (CHUNK_BYTES * 32)  // 16 KB buffer (~92 ms of stereo 44.1kHz audio)

static const char *TAG = "WM8960_RINGBUF";

static RingbufHandle_t audio_ringbuf = NULL;
static i2s_chan_handle_t tx_handle = NULL;

static i2c_master_bus_handle_t i2c_bus = NULL;
static i2c_master_dev_handle_t wm8960_dev = NULL;

struct AudioSetting audio_setting = {
    .current_album = 12,
    .current_song = 0,
    .volume_setting = 50,
    .song_progress = 0.f
};

// =========================================================================
// WM8960 I2C Register Write Helper (7-bit address + 9-bit data)
// =========================================================================
static esp_err_t wm8960_write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint16_t val) {
    uint8_t payload[2];
    payload[0] = (uint8_t)((reg << 1) | ((val >> 8) & 0x01));
    payload[1] = (uint8_t)(val & 0xFF);
    return i2c_master_transmit(dev, payload, 2, 100);
}

// =========================================================================
// WM8960 Playback Initialization Sequence (Waveshare / XYGStudy Verified)
// =========================================================================

static void init_wm8960_i2c(void) {
    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_NUM_0,
        .scl_io_num = I2C_SCL_PIN,
        .sda_io_num = I2C_SDA_PIN,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &i2c_bus));

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = WM8960_I2C_ADDR,
        .scl_speed_hz = 100000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(i2c_bus, &dev_cfg, &wm8960_dev));

    // 1. Reset WM8960 (R15)
    esp_err_t err = ESP_FAIL;
    for (int i = 0; i < 5; i++) {
        err = wm8960_write_reg(wm8960_dev, 0x0F, 0x000);
        if (err == ESP_OK) break;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    ESP_ERROR_CHECK(err);
    vTaskDelay(pdMS_TO_TICKS(50));

    vTaskDelay(pdMS_TO_TICKS(50));

    // 2. Mute DAC & Headphone outputs (Zero-Cross OFF during init so updates apply immediately)
    // R5 (0x05): DACMU = 1 (0x008)
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x05, 0x008));
    // R2 (0x02) & R3 (0x03): OUT1VU (0x100) | Vol = 0x00 (Mute)
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x02, 0x100));
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x03, 0x100));

    // 3. Configure PLL & Audio Interface BEFORE powering up DACs or analog outputs
    // Internal PLL for 24.000 MHz Onboard Crystal -> 11.2896 MHz SYSCLK (44.1 kHz)
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x34, 0x037)); // PLL N=7, Fractional=1
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x35, 0x086)); // PLL K[23:16]
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x36, 0x0C2)); // PLL K[15:8]
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x37, 0x026)); // PLL K[7:0]
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x04, 0x005)); // CLKSEL=PLL, SYSCLKDIV=/1
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x07, 0x002)); // I2S format, 16-bit

    // Enable PLL (R26 bit 0) and give it 10ms to lock cleanly
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x1A, 0x001));
    vTaskDelay(pdMS_TO_TICKS(10));

    // 4. Enable Anti-Pop Bias (POBCTRL=1), Pre-charge Buffers, and Soft-Start
    // R28 (0x1C): POBCTRL (0x080) | BUFDCOPEN (0x010) | BUFIOEN (0x008) | SOFT_ST (0x004) -> 0x09C
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x1C, 0x09C));

    // 5. Enable OUT3 Virtual Ground while VMID is still 0V
    // R26 (0x1A): OUT3 (0x002) | PLL_EN (0x001) -> 0x003
    // ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x1A, 0x003));

    // 6. Ramp VMID slowly from 0V to 1.65V using 2x250k divider (VMIDSEL = 10 -> 0x100)
    // R25 (0x19): VMIDSEL = 250k (0x100) | VREF = 1 (0x040) -> 0x140
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x19, 0x140));
    vTaskDelay(pdMS_TO_TICKS(400));

    // 7. Enable DACs, Output Mixers, and Headphone Drivers while POBCTRL + SOFT_ST are still active
    // R26 (0x1A): DACL (0x100) | DACR (0x080) | LOUT1 (0x040) | ROUT1 (0x020) | OUT3 (0x002) | PLL_EN (0x001) -> 0x1E3
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x1A, 0x1E1));
    // R47 (0x2F): Enable Left & Right Output Mixers (LOMIX = 0x008 | ROMIX = 0x004 -> 0x00C)
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x2F, 0x00C));
    // R34 (0x22) & R37 (0x25): Route Left DAC to Left Mixer & Right DAC to Right Mixer
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x22, 0x100));
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x25, 0x100));

    // Wait for LOUT1/ROUT1 to soft-start slew up to 1.65V (matching OUT3)
    vTaskDelay(pdMS_TO_TICKS(150));

    // 8. Switch VMID to normal 2x50k operating mode (R25 = 0x0C0)
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x19, 0x0C0));
    vTaskDelay(pdMS_TO_TICKS(20));

    // 9. Hand off from Anti-Pop Bias to Normal VMID Bias (clear POBCTRL, BUFDCOPEN, SOFT_ST; keep BUFIOEN)
    // R28 (0x1C): BUFIOEN (0x008) -> 0x008
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x1C, 0x008));
    vTaskDelay(pdMS_TO_TICKS(20));

    // 10. Set DAC Digital Volume = 0 dB and Unmute DAC
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x0A, 0x1FF));
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x0B, 0x1FF));
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x05, 0x000));

    // 11. Smoothly ramp Headphone Volume (R2 & R3) WITHOUT Zero-Cross during digital silence,
    // then enable Zero-Cross (0x080) on the final target volume write
    // for (uint16_t vol = 0x30; vol < VOL_DEFAULT; vol += 2) {
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x02, 0x168));
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x03, 0x168));
    //     vTaskDelay(pdMS_TO_TICKS(4));
    // }
    // Final volume with Zero-Cross enabled for future runtime adjustments
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x02, 0x100 | 0x5A));
    ESP_ERROR_CHECK(wm8960_write_reg(wm8960_dev, 0x03, 0x100 | 0x5A));
}



// =========================================================================
// I2S Standard TX Channel Setup
// =========================================================================
static void init_i2s_tx(void) {
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &tx_handle, NULL));

    i2s_std_config_t std_cfg = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCLK_PIN,
            .ws   = I2S_WS_PIN,
            .dout = I2S_DOUT_PIN,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(tx_handle));
}

// =========================================================================
// CONSUMER TASK: Drains Ring Buffer -> Feeds I2S DMA
// =========================================================================
static void i2s_playback_task(void *arg) {
    uint8_t out_chunk[CHUNK_BYTES];
    size_t bytes_written = 0;

    while (1) {
        size_t item_size = 0;
        uint8_t *data = (uint8_t *)xRingbufferReceiveUpTo(
            audio_ringbuf, &item_size, pdMS_TO_TICKS(20), CHUNK_BYTES
        );

        if (data != NULL && item_size > 0) {
            memcpy(out_chunk, data, item_size);
            vRingbufferReturnItem(audio_ringbuf, (void *)data);

            if (item_size < CHUNK_BYTES) {
                memset(out_chunk + item_size, 0, CHUNK_BYTES - item_size);
            }
        } else {
            memset(out_chunk, 0, CHUNK_BYTES);
        }

        i2s_channel_write(tx_handle, out_chunk, CHUNK_BYTES, &bytes_written, portMAX_DELAY);
    }
}

// =========================================================================
// PRODUCER TASK: Generates PCM Audio -> Pushes to Ring Buffer
// =========================================================================
static void skip_id3v2_tag(FILE *fp) {
    uint8_t hdr[10];
    if (fread(hdr, 1, 10, fp) == 10) {
        if (hdr[0] == 'I' && hdr[1] == 'D' && hdr[2] == '3') {
            uint32_t tag_size = ((uint32_t)(hdr[6] & 0x7F) << 21) |
                                ((uint32_t)(hdr[7] & 0x7F) << 14) |
                                ((uint32_t)(hdr[8] & 0x7F) << 7)  |
                                 (uint32_t)(hdr[9] & 0x7F);
            fseek(fp, tag_size + 10, SEEK_SET);
            return;
        }
    }
    fseek(fp, 0, SEEK_SET);
}


// Stream a 16-bit PCM WAV file into audio_ringbuf with volume scaling & song-skip support
static void play_wav_file(FS *current_song, int16_t *pcm_out) {
    uint32_t wav_rate = 44100;
    uint16_t wav_channels = 2;
    uint32_t bytes_remaining = 0, total_bytes;

    bytes_remaining = total_bytes = current_song->meta_data->total_bytes;

    // ESP_LOGI(TAG, "Playing WAV: %lu Hz, %u ch, %lu bytes", wav_rate, wav_channels, bytes_remaining);

    bool is_first_frame = true;
    // Read up to 1152 frames per chunk (matches MP3 frame size for uniform fade/buffering)
    const size_t max_frames = 1152;
    const size_t bytes_per_input_frame = wav_channels * sizeof(int16_t);

    printf("PLAYING %s\n", current_song->path);
    FILE *fp = fopen(current_song->path, "rb");
    if (!fp) {
        ESP_LOGE(TAG, "Failed to open next song: %s\n", current_song->path);
        exit(-1);
        return;
    }

    while (bytes_remaining > 0) {
        bool song_changed = current_song->path != queue->fs->path;

        size_t max_read = max_frames * bytes_per_input_frame;
        if (max_read > bytes_remaining) {
            max_read = bytes_remaining;
        }

        size_t bytes_read = fread(pcm_out, 1, max_read, fp);
        if (bytes_read == 0) {
            break;
        }
        bytes_remaining -= bytes_read;

        audio_setting.song_progress = ((double)total_bytes - bytes_remaining) / total_bytes * 100.f;

        int samples = bytes_read / bytes_per_input_frame;

        // Convert mono WAV to stereo in-place
        if (wav_channels == 1) {
            for (int i = samples - 1; i >= 0; i--) {
                pcm_out[i * 2]     = pcm_out[i];
                pcm_out[i * 2 + 1] = pcm_out[i];
            }
        }

        float norm = (float)audio_setting.volume_setting / 100.0f;
        float vol_gain = norm * norm;

        if (song_changed) {
            // Fade out cleanly when manually skipped mid-song
            for (int i = 0; i < samples; i++) {
                float fade = 1.0f - ((float)i / (float)samples);
                float total_gain = fade * vol_gain;
                pcm_out[i * 2]     = (int16_t)(pcm_out[i * 2] * total_gain);
                pcm_out[i * 2 + 1] = (int16_t)(pcm_out[i * 2 + 1] * total_gain);
            }
            xRingbufferSend(audio_ringbuf, pcm_out, samples * 2 * sizeof(int16_t), portMAX_DELAY);
            fclose(fp);
            audio_setting.song_progress = 0;
            return;
        } else if (is_first_frame) {
            // Fade in first chunk
            for (int i = 0; i < samples; i++) {
                float fade = (float)i / (float)samples;
                float total_gain = fade * vol_gain;
                pcm_out[i * 2]     = (int16_t)(pcm_out[i * 2] * total_gain);
                pcm_out[i * 2 + 1] = (int16_t)(pcm_out[i * 2 + 1] * total_gain);
            }
            is_first_frame = false;
        } else {
            for (int i = 0; i < samples * 2; i++) {
                pcm_out[i] = (int16_t)(pcm_out[i] * vol_gain);
            }
        }

        xRingbufferSend(audio_ringbuf, pcm_out, samples * 2 * sizeof(int16_t), portMAX_DELAY);
    }
    fclose(fp);
}

static void play_mp3_file(FS *current_song, mp3dec_t *mp3d, uint8_t *file_buff, int16_t *pcm_out) {
    return;

    // // Get total file size and rewind to byte 0 before skipping ID3v2 header
    // fseek(fp, 0, SEEK_END);
    // size_t file_size = ftell(fp);
    // fseek(fp, 0, SEEK_SET);

    // skip_id3v2_tag(fp);
    // size_t start_offset = ftell(fp);
    // if (file_size > start_offset) {
    //     file_size -= start_offset;
    // }

    // mp3dec_frame_info_t info;
    // size_t bytes_left = 0;
    // size_t bytes_consumed = 0;
    // bool is_first_frame = true;

    // while (1) {
    //     bool song_changed = (*playback_song != audio_setting.current_song) || (*playback_album != audio_setting.current_album);

    //     // Refill read buffer if playing normally
    //     if (!song_changed && bytes_left < 4096 && !feof(fp)) {
    //         size_t bytes_read = fread(file_buff + bytes_left, 1, 4096 - bytes_left, fp);
    //         bytes_left += bytes_read;
    //     }

    //     // Exit cleanly if End-of-File reached OR user skipped the song
    //     if (bytes_left == 0 || song_changed) {
    //         if (song_changed && bytes_left > 0) {
    //             int samples = mp3dec_decode_frame(mp3d, file_buff, bytes_left, pcm_out, &info);
    //             if (samples > 0) {
    //                 if (info.channels == 1) {
    //                     for (int i = samples - 1; i >= 0; i--) {
    //                         pcm_out[i * 2]     = pcm_out[i];
    //                         pcm_out[i * 2 + 1] = pcm_out[i];
    //                     }
    //                 }

    //                 float norm = (float)audio_setting.volume_setting / 100.0f;
    //                 float vol_gain = norm * norm;
    //                 for (int i = 0; i < samples; i++) {
    //                     float fade = 1.0f - ((float)i / (float)samples);
    //                     float total_gain = fade * vol_gain;
    //                     pcm_out[i * 2]     = (int16_t)(pcm_out[i * 2] * total_gain);
    //                     pcm_out[i * 2 + 1] = (int16_t)(pcm_out[i * 2 + 1] * total_gain);
    //                 }
    //                 xRingbufferSend(audio_ringbuf, pcm_out, samples * 2 * sizeof(int16_t), portMAX_DELAY);
    //             }
    //         }
    //         break; // Exit while(1) cleanly!
    //     }

    //     // Decode next MP3 frame
    //     int samples = mp3dec_decode_frame(mp3d, file_buff, bytes_left, pcm_out, &info);

    //     if (info.frame_bytes > 0) {
    //         bytes_left -= info.frame_bytes;
    //         bytes_consumed += info.frame_bytes;
    //         memmove(file_buff, file_buff + info.frame_bytes, bytes_left);
    //     } else if (samples == 0) {
    //         // End of valid MP3 frames (e.g., trailing ID3v1 tag)
    //         break;
    //     }

    //     if (file_size > 0) {
    //         audio_setting.song_progress = 100.0f * (float)bytes_consumed / (float)file_size;
    //     }

    //     if (samples > 0) {
    //         if (info.channels == 1) {
    //             for (int i = samples - 1; i >= 0; i--) {
    //                 pcm_out[i * 2]     = pcm_out[i];
    //                 pcm_out[i * 2 + 1] = pcm_out[i];
    //             }
    //         }

    //         float norm = (float)audio_setting.volume_setting / 100.0f;
    //         float vol_gain = norm * norm;

    //         if (is_first_frame) {
    //             for (int i = 0; i < samples; i++) {
    //                 float fade = (float)i / (float)samples;
    //                 float total_gain = fade * vol_gain;
    //                 pcm_out[i * 2]     = (int16_t)(pcm_out[i * 2] * total_gain);
    //                 pcm_out[i * 2 + 1] = (int16_t)(pcm_out[i * 2 + 1] * total_gain);
    //             }
    //             is_first_frame = false;
    //         } else {
    //             for (int i = 0; i < samples * 2; i++) {
    //                 pcm_out[i] = (int16_t)(pcm_out[i] * vol_gain);
    //             }
    //         }

    //         size_t pcm_bytes = samples * 2 * sizeof(int16_t);
    //         xRingbufferSend(audio_ringbuf, pcm_out, pcm_bytes, portMAX_DELAY);
    //     }
    // }
}


static void audio_producer_task(void *arg) {
    mp3dec_t *mp3d = heap_caps_malloc(sizeof(mp3dec_t), MALLOC_CAP_SPIRAM);
    mp3dec_init(mp3d);
    int16_t *pcm_out   = heap_caps_malloc(MINIMP3_MAX_SAMPLES_PER_FRAME * sizeof(int16_t), MALLOC_CAP_SPIRAM);


    // int playback_album = audio_setting.current_album;
    // int playback_song = audio_setting.current_song;

    uint8_t *file_buff = heap_caps_malloc(4096, MALLOC_CAP_DMA);

    while (1) {
        if(has_extension(queue->fs->path, ".wav")) {
            play_wav_file((queue)->fs, pcm_out);
            // 1. Fade out the last frame if skipped mid-song
        } else if(has_extension(queue->fs->path, ".mp3")) {
            play_mp3_file(queue->fs, mp3d, file_buff, pcm_out);
        }
        ESP_LOGI(TAG,"Changing song");
        audio_setting.current_song += 1;

        // 2. Send 5 frames of pure zeros (1152 stereo samples per frame = 4608 bytes)
        size_t zero_frame_bytes = 1152 * 2 * sizeof(int16_t);
        memset(pcm_out, 0, zero_frame_bytes);
        for (int f = 0; f < 5; f++) {
            xRingbufferSend(audio_ringbuf, pcm_out, zero_frame_bytes, portMAX_DELAY);
        }

            // // Wrap around safely if current_song goes past playlist bounds
        // TODO Update this
        // if (audio_setting.current_song >= (int)fs->children[playback_album]->len) {
        //     audio_setting.current_song = 0;
        // } else if (audio_setting.current_song < 0) {
        //     audio_setting.current_song = (int)fs->children[playback_album]->len - 1;
        // }
        if(audio_setting.song_progress != 0) {
            queue = queue->next;
        }

        // playback_song = audio_setting.current_song;
        // playback_album = audio_setting.current_album;

        // ESP_LOGI(TAG, "Going to next song [%d]: %s", playback_song, fs->children[playback_album]->children[playback_song]->path);
    }

    // if (fp) fclose(fp);
    free(pcm_out);
    vTaskDelete(NULL);
}

static void volume_task(void *arg) {
    // Configure the GPIO as an input with internal pull-up enabled
    const int GPIO_VOL_DOWN = 47;
    const int GPIO_VOL_UP   = 17;
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << GPIO_VOL_DOWN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);
    gpio_config_t io_conf_2 = {
        .pin_bit_mask = (1ULL << GPIO_VOL_UP),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf_2);
    int flag_down = false, flag_up = false;
    int ticks = 0, ticks_2 = 0;
    while(1) {
        int level = gpio_get_level(GPIO_VOL_DOWN);
        if (level == 0) {
            printf("button pressed\n");
            if(flag_down == false || ticks > 5) {
                audio_setting.volume_setting-=5;
                audio_setting.volume_setting = MAX(0, audio_setting.volume_setting);
            }
            flag_down = true;
            ticks++;
        } else {
            flag_down = false;
            ticks = 0;
        }
        level = gpio_get_level(GPIO_VOL_UP);
        if (level == 0) {
            printf("button pressed\n");
            if(flag_up == false || ticks_2 > 5) {
                audio_setting.volume_setting+=5;
                audio_setting.volume_setting = MIN(100, audio_setting.volume_setting);
            }
            flag_up = true;
            ticks_2++;
        } else {
            flag_up = false;
            ticks_2 = 0;
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }

}

// =========================================================================
// Main Application Entry Point
// =========================================================================
void start_audio(void) {
    int time = esp_timer_get_time();
    srand((unsigned int)time);

    init_queue();
    set_queue(make_ordered_queue(fs->children[rand() % 20]));
    
    vTaskDelay(pdMS_TO_TICKS(2000));

    ESP_LOGI(TAG, "Initializing WM8960 over I2C...");
    init_wm8960_i2c();

    ESP_LOGI(TAG, "Initializing I2S TX peripheral with MCLK on GPIO 16...");
    init_i2s_tx();

    audio_ringbuf = xRingbufferCreateWithCaps(RINGBUF_SIZE, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);


    configASSERT(audio_ringbuf != NULL);

    // init_fs();

    // audio_setting.current_album = 0 + (rand() % (fs->len));
    printf("Current album %d, %s\n",audio_setting.current_album, fs->children[audio_setting.current_album]->path);

    ESP_LOGI(TAG, "Starting audio tasks...");
    xTaskCreatePinnedToCore(
        i2s_playback_task, "i2s_playback", 4096, NULL, configMAX_PRIORITIES - 2, NULL, 1
    );
    xTaskCreatePinnedToCore(
        audio_producer_task, "audio_producer", 8192, NULL, 6, NULL, 0
    );
    xTaskCreatePinnedToCore(
        volume_task, "volume_task", 3072, NULL, 4, NULL, 0
    );
    printf("MAIN THREAD\n");
}