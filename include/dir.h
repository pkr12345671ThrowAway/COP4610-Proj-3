/*
 * dir.h - Directory entry helpers shared by every command.
 *
 * Converts between user names and the 11-byte short-name field, walks the
 * entries of a directory's cluster chain, finds entries by name, and adds or
 * removes entries (extending the directory with a new cluster when it is full).
 */
#pragma once

#include "fat32.h"

#include <stdbool.h>
#include <stdint.h>

#define ATTR_READ_ONLY      0x01
#define ATTR_HIDDEN         0x02
#define ATTR_SYSTEM         0x04
#define ATTR_VOLUME_ID      0x08
#define ATTR_DIRECTORY      0x10
#define ATTR_ARCHIVE        0x20
#define ATTR_LONG_NAME      0x0F /* READ_ONLY | HIDDEN | SYSTEM | VOLUME_ID */
#define ATTR_LONG_NAME_MASK 0x3F

#define DIR_ENTRY_SIZE   32
#define DIR_NAME_LEN     11   /* 8 name + 3 extension bytes */
#define DIR_ENTRY_FREE   0xE5 /* DIR_Name[0] of a deleted entry */
#define DIR_ENTRY_END    0x00 /* DIR_Name[0] of the entry after the last one in use */
#define NAME_BUF_LEN     13   /* longest printable name ("NAME.EXT") plus '\0' */
#define MAX_LFN_ENTRIES  20   /* long-name entries that can precede one short entry */

/* One 32-byte short-name directory entry, exactly as stored on disk. */
typedef struct __attribute__((packed)) {
    uint8_t name[DIR_NAME_LEN]; /* DIR_Name */
    uint8_t attr;               /* DIR_Attr */
    uint8_t nt_res;             /* DIR_NTRes */
    uint8_t crt_time_tenth;     /* DIR_CrtTimeTenth */
    uint16_t crt_time;          /* DIR_CrtTime */
    uint16_t crt_date;          /* DIR_CrtDate */
    uint16_t lst_acc_date;      /* DIR_LstAccDate */
    uint16_t fst_clus_hi;       /* DIR_FstClusHI */
    uint16_t wrt_time;          /* DIR_WrtTime */
    uint16_t wrt_date;          /* DIR_WrtDate */
    uint16_t fst_clus_lo;       /* DIR_FstClusLO */
    uint32_t file_size;         /* DIR_FileSize */
} dir_entry_t;

/* A directory entry together with where it lives in the image. */
typedef struct {
    dir_entry_t entry;
    uint64_t offset;      /* absolute byte offset of the short entry */
    uint32_t dir_cluster; /* first cluster of the directory holding it */
    int lfn_count;        /* long-name entries directly before it */
    uint64_t lfn_offsets[MAX_LFN_ENTRIES];
} dir_slot_t;

/* Called for each live entry by dir_iterate. Return non-zero to stop early. */
typedef int (*dir_visit_fn)(const dir_slot_t *slot, void *ctx);

/* Names */
bool name_is_valid(const char *name);
void name_to_raw(const char *name, uint8_t raw[DIR_NAME_LEN]);
void raw_to_name(const uint8_t raw[DIR_NAME_LEN], char out[NAME_BUF_LEN]);

/* Entry fields */
bool entry_is_dir(const dir_entry_t *entry);
uint32_t entry_cluster(const dir_entry_t *entry);
void entry_set_cluster(dir_entry_t *entry, uint32_t clus);
void entry_init(dir_entry_t *entry, const uint8_t raw[DIR_NAME_LEN], uint8_t attr,
                uint32_t clus);
void entry_touch(dir_entry_t *entry);

/* Directories */
uint32_t dir_resolve_cluster(const fat32_t *img, uint32_t clus);
int dir_iterate(fat32_t *img, uint32_t dir_clus, dir_visit_fn visit, void *ctx);
int dir_find(fat32_t *img, uint32_t dir_clus, const char *name, dir_slot_t *out);
int dir_find_free_slot(fat32_t *img, uint32_t dir_clus, uint64_t *offset, uint32_t *last);
int dir_add_entry(fat32_t *img, uint32_t dir_clus, const dir_entry_t *entry,
                  dir_slot_t *out);
int dir_write_entry(fat32_t *img, uint64_t offset, const dir_entry_t *entry);
int dir_remove_entry(fat32_t *img, const dir_slot_t *slot);
