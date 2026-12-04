/*
 * openfile.h - The open file table (at most MAX_OPEN_FILES files at once).
 *
 * An open file is identified by the image offset of its directory entry, which
 * is unique even for empty files (they all have first cluster 0).
 * open/close/lsof/lseek/read (Part 4) fill in and use this table; write and mv
 * (Part 5) look entries up in it.
 */
#pragma once

#include "dir.h"

#include <stdbool.h>
#include <stdint.h>

#define MAX_OPEN_FILES 10
#define FS_PATH_MAX    1024 /* longest path kept for the prompt and lsof */

#define OFT_MODE_READ  0x1
#define OFT_MODE_WRITE 0x2

typedef struct {
    bool in_use;
    char name[NAME_BUF_LEN]; /* name as printed, e.g. "HELLO" */
    int mode;                /* OFT_MODE_READ and/or OFT_MODE_WRITE */
    uint32_t offset;         /* current read/write position in bytes */
    uint32_t dir_cluster;    /* first cluster of the directory holding the file */
    uint64_t entry_offset;   /* image offset of the file's directory entry */
    char path[FS_PATH_MAX];  /* directory path when opened, e.g. "/BLUE" */
} open_file_t;

void oft_init(open_file_t table[MAX_OPEN_FILES]);
open_file_t *oft_find_by_entry(open_file_t table[MAX_OPEN_FILES], uint64_t entry_offset);
bool oft_any_in_dir(const open_file_t table[MAX_OPEN_FILES], uint32_t dir_cluster);
