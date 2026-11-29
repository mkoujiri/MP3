#include "util.h"

char *url_encode(const char *str) {
    if (!str) return NULL;

    const char *hex = "0123456789ABCDEF";
    size_t len = strlen(str);
    // Worst-case size: every character becomes %XX (3x) + null terminator
    char *encoded = malloc(len * 3 + 1);
    if (!encoded) return NULL;

    char *p = encoded;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)str[i];
        // Leave RFC 3986 unreserved characters untouched
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/') {
            *p++ = c;
        } else {
            *p++ = '%';
            *p++ = hex[c >> 4];
            *p++ = hex[c & 0x0F];
        }
    }
    *p = '\0';
    return encoded;
}

int create_parent_dirs(const char *filepath) {
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "%s", filepath);
    printf("Creating parent directories %s\n", tmp);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if(strcmp("/music",tmp)!=0 && mkdir(tmp, 0755) != 0 && errno != EEXIST) {
                return -1;
            }
            *p = '/';
        }
    }
    return 0;
}

// Check if a file is either .mp3 or .wav (case-insensitive)
bool has_extension(const char *path, const char *ext) {
    if (!path) return false;
    const char *dot = strrchr(path, '.');
    return (dot != NULL && strcasecmp(dot, ext) == 0);
}