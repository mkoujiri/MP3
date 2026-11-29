#ifndef UTIL_H
#define UTIL_H

#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <sys/stat.h>

#include <stdio.h>

char *url_encode(const char *str);

int create_parent_dirs(const char *filepath);

bool has_extension(const char *path, const char *ext);

#endif // UTIL_H