/*
 * dir.c - Directory entry helpers: name conversion, walking a directory's
 * cluster chain, lookups by name, and adding/removing entries.
 */
#include "dir.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Compile-time check that the on-disk struct is exactly 32 bytes. */
typedef char dir_entry_size_check[(sizeof(dir_entry_t) == DIR_ENTRY_SIZE) ? 1 : -1];

#define SHORT_BASE_LEN 8
#define SHORT_EXT_LEN  3

/* Characters allowed in a short name besides letters and digits. */
static const char NAME_SPECIAL_CHARS[] = "!#$%&'()-@^_`{}~";

/*
 * A valid name is 1-11 characters of letters, digits, or the special characters
 * above. Names have no extension, so '.' (and therefore "." and "..") is refused.
 */
bool name_is_valid(const char *name)
{
    size_t len = strlen(name);

    if (len == 0 || len > DIR_NAME_LEN)
        return false;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)name[i];
        if (!isalnum(c) && strchr(NAME_SPECIAL_CHARS, c) == NULL)
            return false;
    }
    return true;
}

/* Upper-cases name into the space-padded 11-byte DIR_Name field. */
void name_to_raw(const char *name, uint8_t raw[DIR_NAME_LEN])
{
    size_t len = strlen(name);

    memset(raw, ' ', DIR_NAME_LEN);
    if (len > DIR_NAME_LEN)
        len = DIR_NAME_LEN;
    for (size_t i = 0; i < len; i++)
        raw[i] = (uint8_t)toupper((unsigned char)name[i]);
}

/* Turns a DIR_Name field back into a printable, null-terminated name. */
void raw_to_name(const uint8_t raw[DIR_NAME_LEN], char out[NAME_BUF_LEN])
{
    int base_len = SHORT_BASE_LEN;
    int ext_len = SHORT_EXT_LEN;
    int pos = 0;

    while (base_len > 0 && raw[base_len - 1] == ' ')
        base_len--;
    while (ext_len > 0 && raw[SHORT_BASE_LEN + ext_len - 1] == ' ')
        ext_len--;

    memcpy(out, raw, (size_t)base_len);
    pos = base_len;
    /* A full 8-character base means a long name spilled into the extension. */
    if (ext_len > 0 && base_len < SHORT_BASE_LEN)
        out[pos++] = '.';
    memcpy(out + pos, raw + SHORT_BASE_LEN, (size_t)ext_len);
    out[pos + ext_len] = '\0';
    if (out[0] == 0x05)
        out[0] = (char)DIR_ENTRY_FREE; /* 0x05 stands in for a real leading 0xE5 */
}

bool entry_is_dir(const dir_entry_t *entry)
{
    return (entry->attr & ATTR_DIRECTORY) != 0;
}

uint32_t entry_cluster(const dir_entry_t *entry)
{
    return ((uint32_t)entry->fst_clus_hi << 16) | entry->fst_clus_lo;
}

void entry_set_cluster(dir_entry_t *entry, uint32_t clus)
{
    entry->fst_clus_hi = (uint16_t)(clus >> 16);
    entry->fst_clus_lo = (uint16_t)(clus & 0xFFFF);
}

/* Current local date in FAT format (0 if unavailable). */
static uint16_t fat_date_now(void)
{
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);

    if (tm == NULL || tm->tm_year < 80)
        return 0;
    return (uint16_t)(((tm->tm_year - 80) << 9) | ((tm->tm_mon + 1) << 5) | tm->tm_mday);
}

/* Current local time of day in FAT format (2-second resolution). */
static uint16_t fat_time_now(void)
{
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);

    if (tm == NULL)
        return 0;
    return (uint16_t)((tm->tm_hour << 11) | (tm->tm_min << 5) | (tm->tm_sec / 2));
}

/* Builds a fresh entry with the given name, attributes and first cluster. */
void entry_init(dir_entry_t *entry, const uint8_t raw[DIR_NAME_LEN], uint8_t attr,
                uint32_t clus)
{
    memset(entry, 0, sizeof(*entry));
    memcpy(entry->name, raw, DIR_NAME_LEN);
    entry->attr = attr;
    entry_set_cluster(entry, clus);
    entry->crt_date = fat_date_now();
    entry->crt_time = fat_time_now();
    entry->wrt_date = entry->crt_date;
    entry->wrt_time = entry->crt_time;
    entry->lst_acc_date = entry->crt_date;
}

/* Marks an entry as modified now. */
void entry_touch(dir_entry_t *entry)
{
    entry->wrt_date = fat_date_now();
    entry->wrt_time = fat_time_now();
    entry->lst_acc_date = entry->wrt_date;
}

/* ".." entries store 0 to mean the root directory; map that to the real root cluster. */
uint32_t dir_resolve_cluster(const fat32_t *img, uint32_t clus)
{
    return clus == 0 ? img->bpb.root_clus : clus;
}

/*
 * Calls visit for every live short-name entry (including "." and "..") in the
 * directory, skipping deleted, long-name, and volume-label entries.
 * Returns 0 when all entries were visited, 1 if visit stopped early, -1 on error.
 */
int dir_iterate(fat32_t *img, uint32_t dir_clus, dir_visit_fn visit, void *ctx)
{
    uint32_t clus = dir_resolve_cluster(img, dir_clus);
    uint32_t visited = 0;
    uint8_t *buf = malloc(img->cluster_size);
    dir_slot_t slot;
    int lfn_count = 0;
    int result = 0;

    if (buf == NULL) {
        fprintf(stderr, "Error: out of memory\n");
        return -1;
    }
    memset(&slot, 0, sizeof(slot));
    slot.dir_cluster = clus;

    while (clus != 0 && result == 0) {
        uint64_t base = cluster_offset(img, clus);

        if (!cluster_is_valid(img, clus) || ++visited > img->data_clusters) {
            fprintf(stderr, "Error: corrupt directory cluster chain\n");
            result = -1;
            break;
        }
        if (image_read(img, base, buf, img->cluster_size) < 0) {
            result = -1;
            break;
        }

        for (uint32_t i = 0; i < img->cluster_size && result == 0; i += DIR_ENTRY_SIZE) {
            uint8_t first = buf[i];
            uint8_t attr = buf[i + 11];

            if (first == DIR_ENTRY_END) {
                free(buf);
                return 0;
            }
            if (first == DIR_ENTRY_FREE) {
                lfn_count = 0;
                continue;
            }
            if ((attr & ATTR_LONG_NAME_MASK) == ATTR_LONG_NAME) {
                if (lfn_count < MAX_LFN_ENTRIES)
                    slot.lfn_offsets[lfn_count++] = base + i;
                continue;
            }
            if (attr & ATTR_VOLUME_ID) {
                lfn_count = 0;
                continue;
            }

            memcpy(&slot.entry, buf + i, sizeof(slot.entry));
            slot.offset = base + i;
            slot.lfn_count = lfn_count;
            lfn_count = 0;
            if (visit(&slot, ctx) != 0)
                result = 1;
        }
        if (result == 0 && fat_next_cluster(img, clus, &clus) < 0)
            result = -1;
    }
    free(buf);
    return result;
}

typedef struct {
    uint8_t raw[DIR_NAME_LEN];
    dir_slot_t *out;
} find_ctx_t;

static int match_name(const dir_slot_t *slot, void *ctx)
{
    find_ctx_t *find = ctx;

    if (memcmp(slot->entry.name, find->raw, DIR_NAME_LEN) != 0)
        return 0;
    *find->out = *slot;
    return 1;
}

/*
 * Looks up name (case-insensitive) in a directory. "." and ".." work too.
 * Returns 1 if found (filling *out), 0 if not, -1 on error.
 */
int dir_find(fat32_t *img, uint32_t dir_clus, const char *name, dir_slot_t *out)
{
    find_ctx_t find;

    name_to_raw(name, find.raw);
    find.out = out;
    return dir_iterate(img, dir_clus, match_name, &find);
}

/*
 * Finds the first unused 32-byte slot (deleted or never used) in a directory.
 * Returns 1 and sets *offset if one exists. Returns 0 if the directory is full,
 * with *last set to its final cluster so the caller can extend it. -1 on error.
 */
int dir_find_free_slot(fat32_t *img, uint32_t dir_clus, uint64_t *offset, uint32_t *last)
{
    uint32_t clus = dir_resolve_cluster(img, dir_clus);
    uint32_t visited = 0;
    uint8_t *buf = malloc(img->cluster_size);
    int result = 0;

    if (buf == NULL) {
        fprintf(stderr, "Error: out of memory\n");
        return -1;
    }
    *last = clus;
    while (clus != 0) {
        uint64_t base = cluster_offset(img, clus);

        if (!cluster_is_valid(img, clus) || ++visited > img->data_clusters ||
            image_read(img, base, buf, img->cluster_size) < 0) {
            result = -1;
            break;
        }
        for (uint32_t i = 0; i < img->cluster_size; i += DIR_ENTRY_SIZE) {
            if (buf[i] == DIR_ENTRY_FREE || buf[i] == DIR_ENTRY_END) {
                *offset = base + i;
                free(buf);
                return 1;
            }
        }
        *last = clus;
        if (fat_next_cluster(img, clus, &clus) < 0) {
            result = -1;
            break;
        }
    }
    free(buf);
    return result;
}

int dir_write_entry(fat32_t *img, uint64_t offset, const dir_entry_t *entry)
{
    return image_write(img, offset, entry, sizeof(*entry));
}

/*
 * Stores entry in the first unused slot of a directory, growing the directory
 * by one zeroed cluster when every slot is taken. Fills *out if not NULL.
 */
int dir_add_entry(fat32_t *img, uint32_t dir_clus, const dir_entry_t *entry,
                  dir_slot_t *out)
{
    uint64_t offset;
    uint32_t last;
    int found = dir_find_free_slot(img, dir_clus, &offset, &last);

    if (found < 0)
        return -1;
    if (found == 0) {
        uint32_t new_clus;
        if (fat_extend_chain(img, last, &new_clus) < 0)
            return -1;
        offset = cluster_offset(img, new_clus);
    }
    if (dir_write_entry(img, offset, entry) < 0)
        return -1;

    if (out != NULL) {
        memset(out, 0, sizeof(*out));
        out->entry = *entry;
        out->offset = offset;
        out->dir_cluster = dir_resolve_cluster(img, dir_clus);
    }
    return 0;
}

/* Marks an entry, and any long-name entries in front of it, as deleted (0xE5). */
int dir_remove_entry(fat32_t *img, const dir_slot_t *slot)
{
    const uint8_t mark = DIR_ENTRY_FREE;

    for (int i = 0; i < slot->lfn_count; i++) {
        if (image_write(img, slot->lfn_offsets[i], &mark, 1) < 0)
            return -1;
    }
    return image_write(img, slot->offset, &mark, 1);
}
