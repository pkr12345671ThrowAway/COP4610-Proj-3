/*
 * filesys.h - State of the shell: the mounted image, the current working
 * directory, and the open file table. One instance is passed to every command.
 */
#pragma once

#include "fat32.h"
#include "openfile.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    fat32_t img;
    const char *image_name;       /* image file name shown in the prompt */
    uint32_t cwd_cluster;         /* first cluster of the cwd (root cluster at root) */
    char cwd_path[FS_PATH_MAX];   /* "" at the root, otherwise e.g. "/BLUE/BLUE1" */
    open_file_t open_files[MAX_OPEN_FILES];
    bool running;                 /* cleared by the exit command */
} filesys_t;

int filesys_init(filesys_t *fs, const char *image_path);
void filesys_shutdown(filesys_t *fs);
