/*
 * fat32.c - Low-level access to a FAT32 image: boot sector parsing, raw byte
 * I/O, cluster arithmetic, and File Allocation Table (FAT) manipulation.
 */
#include "fat32.h"

#include <stdlib.h>
#include <string.h>

#define BOOT_SECTOR_SIZE   512
#define FAT_SCAN_CHUNK     512        /* FAT entries read at once while scanning */
#define FSINFO_LEAD_SIG    0x41615252u
#define FSINFO_STRUC_SIG   0x61417272u
#define FSINFO_FREE_OFFSET 488        /* FSI_Free_Count */
#define FSINFO_NEXT_OFFSET 492        /* FSI_Nxt_Free */

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void write_le32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value & 0xFF);
    p[1] = (uint8_t)((value >> 8) & 0xFF);
    p[2] = (uint8_t)((value >> 16) & 0xFF);
    p[3] = (uint8_t)((value >> 24) & 0xFF);
}

static bool is_power_of_two(uint32_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

/* Copies the BPB fields we need out of the raw boot sector. */
static void parse_bpb(const uint8_t *sector, bpb_t *bpb)
{
    bpb->bytes_per_sec = read_le16(sector + 11);
    bpb->sec_per_clus = sector[13];
    bpb->rsvd_sec_cnt = read_le16(sector + 14);
    bpb->num_fats = sector[16];
    bpb->tot_sec32 = read_le32(sector + 32);
    bpb->fat_sz32 = read_le32(sector + 36);
    bpb->root_clus = read_le32(sector + 44);
    bpb->fs_info = read_le16(sector + 48);
}

/* Returns NULL if the boot sector looks like FAT32, otherwise a reason it does not. */
static const char *validate_bpb(const uint8_t *sector, const bpb_t *bpb)
{
    if (sector[510] != 0x55 || sector[511] != 0xAA)
        return "missing boot sector signature";
    if (bpb->bytes_per_sec < 512 || bpb->bytes_per_sec > 4096 ||
        !is_power_of_two(bpb->bytes_per_sec))
        return "invalid bytes per sector";
    if (!is_power_of_two(bpb->sec_per_clus))
        return "invalid sectors per cluster";
    if (bpb->rsvd_sec_cnt == 0 || bpb->num_fats == 0)
        return "invalid reserved region";
    if (bpb->fat_sz32 == 0 || bpb->tot_sec32 == 0)
        return "not a FAT32 volume";
    return NULL;
}

/* Computes values derived from the BPB (data region start, cluster counts, ...). */
static const char *compute_layout(fat32_t *img)
{
    const bpb_t *bpb = &img->bpb;
    uint64_t first_data = (uint64_t)bpb->rsvd_sec_cnt +
                          (uint64_t)bpb->num_fats * bpb->fat_sz32;

    if (first_data >= bpb->tot_sec32)
        return "FAT region is larger than the volume";

    img->first_data_sector = (uint32_t)first_data;
    img->data_clusters = (bpb->tot_sec32 - img->first_data_sector) / bpb->sec_per_clus;
    img->fat_entries = (uint32_t)((uint64_t)bpb->fat_sz32 * bpb->bytes_per_sec / 4);
    img->cluster_size = (uint32_t)bpb->bytes_per_sec * bpb->sec_per_clus;
    img->image_size = (uint64_t)bpb->tot_sec32 * bpb->bytes_per_sec;

    /* Usable clusters are 2 .. data_clusters + 1, limited by the FAT size. */
    img->max_cluster = img->data_clusters + 2;
    if (img->max_cluster > img->fat_entries)
        img->max_cluster = img->fat_entries;

    if (!cluster_is_valid(img, bpb->root_clus))
        return "invalid root cluster";
    return NULL;
}

int fat32_mount(fat32_t *img, const char *path)
{
    uint8_t sector[BOOT_SECTOR_SIZE];
    const char *problem = NULL;
    long file_size;

    memset(img, 0, sizeof(*img));
    img->fp = fopen(path, "r+b");
    if (img->fp == NULL) {
        fprintf(stderr, "Error: cannot open image file '%s'\n", path);
        return -1;
    }

    if (fread(sector, 1, sizeof(sector), img->fp) != sizeof(sector)) {
        problem = "file is too small to hold a boot sector";
    } else {
        parse_bpb(sector, &img->bpb);
        problem = validate_bpb(sector, &img->bpb);
        if (problem == NULL)
            problem = compute_layout(img);
    }

    if (problem == NULL) {
        if (fseek(img->fp, 0, SEEK_END) != 0 || (file_size = ftell(img->fp)) < 0)
            problem = "cannot determine file size";
        else if ((uint64_t)file_size < img->image_size)
            problem = "image file is truncated";
    }

    if (problem != NULL) {
        fprintf(stderr, "Error: '%s' is not a valid FAT32 image (%s)\n", path, problem);
        fclose(img->fp);
        img->fp = NULL;
        return -1;
    }
    return 0;
}

void fat32_unmount(fat32_t *img)
{
    if (img->fp != NULL) {
        fclose(img->fp);
        img->fp = NULL;
    }
}

int image_read(fat32_t *img, uint64_t offset, void *buf, size_t len)
{
    if (offset + len > img->image_size || fseek(img->fp, (long)offset, SEEK_SET) != 0 ||
        fread(buf, 1, len, img->fp) != len) {
        fprintf(stderr, "Error: failed to read from image\n");
        return -1;
    }
    return 0;
}

int image_write(fat32_t *img, uint64_t offset, const void *buf, size_t len)
{
    if (offset + len > img->image_size || fseek(img->fp, (long)offset, SEEK_SET) != 0 ||
        fwrite(buf, 1, len, img->fp) != len || fflush(img->fp) != 0) {
        fprintf(stderr, "Error: failed to write to image\n");
        return -1;
    }
    return 0;
}

bool cluster_is_valid(const fat32_t *img, uint32_t clus)
{
    return clus >= 2 && clus < img->max_cluster;
}

bool cluster_is_eoc(uint32_t fat_value)
{
    return (fat_value & FAT_ENTRY_MASK) >= FAT_EOC_MIN;
}

/* Byte offset of the first byte of a data cluster. */
uint64_t cluster_offset(const fat32_t *img, uint32_t clus)
{
    uint64_t sector = img->first_data_sector + (uint64_t)(clus - 2) * img->bpb.sec_per_clus;
    return sector * img->bpb.bytes_per_sec;
}

/* Byte offset of the FAT entry for clus inside FAT copy number fat_index. */
static uint64_t fat_entry_offset(const fat32_t *img, uint32_t fat_index, uint32_t clus)
{
    uint64_t fat_start = (uint64_t)img->bpb.rsvd_sec_cnt +
                         (uint64_t)fat_index * img->bpb.fat_sz32;
    return fat_start * img->bpb.bytes_per_sec + (uint64_t)clus * 4;
}

int fat_get(fat32_t *img, uint32_t clus, uint32_t *value)
{
    uint8_t raw[4];

    if (clus >= img->fat_entries || image_read(img, fat_entry_offset(img, 0, clus), raw, 4) < 0)
        return -1;
    *value = read_le32(raw) & FAT_ENTRY_MASK;
    return 0;
}

/* Writes value into every FAT copy, keeping the reserved top 4 bits of each entry. */
int fat_set(fat32_t *img, uint32_t clus, uint32_t value)
{
    uint8_t raw[4];

    if (clus >= img->fat_entries)
        return -1;
    for (uint32_t i = 0; i < img->bpb.num_fats; i++) {
        uint64_t offset = fat_entry_offset(img, i, clus);
        if (image_read(img, offset, raw, 4) < 0)
            return -1;
        write_le32(raw, (read_le32(raw) & ~FAT_ENTRY_MASK) | (value & FAT_ENTRY_MASK));
        if (image_write(img, offset, raw, 4) < 0)
            return -1;
    }
    return 0;
}

/* Follows the chain one step. *next is set to 0 when clus is the last cluster. */
int fat_next_cluster(fat32_t *img, uint32_t clus, uint32_t *next)
{
    uint32_t value;

    if (fat_get(img, clus, &value) < 0)
        return -1;
    if (cluster_is_eoc(value)) {
        *next = 0;
        return 0;
    }
    if (!cluster_is_valid(img, value)) {
        fprintf(stderr, "Error: corrupt cluster chain at cluster %u\n", clus);
        return -1;
    }
    *next = value;
    return 0;
}

/* Counts the clusters in the chain starting at first and reports the last one. */
int fat_chain_length(fat32_t *img, uint32_t first, uint32_t *length, uint32_t *last)
{
    uint32_t clus = first;
    uint32_t count = 0;

    *length = 0;
    *last = 0;
    while (clus != 0) {
        if (!cluster_is_valid(img, clus) || ++count > img->data_clusters) {
            fprintf(stderr, "Error: corrupt cluster chain starting at cluster %u\n", first);
            return -1;
        }
        *last = clus;
        if (fat_next_cluster(img, clus, &clus) < 0)
            return -1;
    }
    *length = count;
    return 0;
}

/*
 * Scans the FAT for free clusters, stopping once `needed` have been seen.
 * Reports the lowest free cluster (0 if none) and how many were seen.
 */
static int fat_scan_free(fat32_t *img, uint32_t needed, uint32_t *first_free, uint32_t *found)
{
    uint8_t buf[FAT_SCAN_CHUNK * 4];
    uint32_t clus = 2;

    *first_free = 0;
    *found = 0;
    while (clus < img->max_cluster && *found < needed) {
        uint32_t count = img->max_cluster - clus;
        if (count > FAT_SCAN_CHUNK)
            count = FAT_SCAN_CHUNK;
        if (image_read(img, fat_entry_offset(img, 0, clus), buf, (size_t)count * 4) < 0)
            return -1;
        for (uint32_t i = 0; i < count && *found < needed; i++) {
            if ((read_le32(buf + i * 4) & FAT_ENTRY_MASK) == FAT_FREE) {
                if (*found == 0)
                    *first_free = clus + i;
                (*found)++;
            }
        }
        clus += count;
    }
    return 0;
}

/* Returns 1 if at least `needed` clusters are free, 0 if not, -1 on I/O error. */
int fat_has_free(fat32_t *img, uint32_t needed)
{
    uint32_t first_free;
    uint32_t found;

    if (needed == 0)
        return 1;
    if (fat_scan_free(img, needed, &first_free, &found) < 0)
        return -1;
    return found >= needed ? 1 : 0;
}

/* Allocates the lowest free cluster, zero-fills it, and marks it end-of-chain. */
int fat_alloc_cluster(fat32_t *img, uint32_t *out)
{
    uint32_t clus;
    uint32_t found;
    uint8_t *zeros;
    int status;

    if (fat_scan_free(img, 1, &clus, &found) < 0)
        return -1;
    if (found == 0) {
        fprintf(stderr, "Error: no free clusters left in the image\n");
        return -1;
    }

    zeros = calloc(1, img->cluster_size);
    if (zeros == NULL) {
        fprintf(stderr, "Error: out of memory\n");
        return -1;
    }
    status = image_write(img, cluster_offset(img, clus), zeros, img->cluster_size);
    free(zeros);
    if (status < 0 || fat_set(img, clus, FAT_EOC) < 0)
        return -1;

    fsinfo_adjust(img, -1, clus);
    *out = clus;
    return 0;
}

/* Allocates a new cluster and links it after `last`, the current end of a chain. */
int fat_extend_chain(fat32_t *img, uint32_t last, uint32_t *out)
{
    uint32_t clus;

    if (fat_alloc_cluster(img, &clus) < 0)
        return -1;
    if (fat_set(img, last, clus) < 0)
        return -1;
    *out = clus;
    return 0;
}

/*
 * Keeps the FSInfo sector's free-cluster count in step with allocations
 * (delta < 0) and frees (delta > 0). next_hint of 0 leaves the hint alone.
 * The FSInfo values are only hints, so an image without FSInfo is not an error.
 */
int fsinfo_adjust(fat32_t *img, int32_t delta, uint32_t next_hint)
{
    uint8_t sector[BOOT_SECTOR_SIZE];
    uint64_t offset = (uint64_t)img->bpb.fs_info * img->bpb.bytes_per_sec;
    uint32_t free_count;

    if (img->bpb.fs_info == 0 || img->bpb.fs_info >= img->bpb.rsvd_sec_cnt)
        return 0;
    if (image_read(img, offset, sector, sizeof(sector)) < 0)
        return -1;
    if (read_le32(sector) != FSINFO_LEAD_SIG || read_le32(sector + 484) != FSINFO_STRUC_SIG)
        return 0;

    free_count = read_le32(sector + FSINFO_FREE_OFFSET);
    if (free_count != FSINFO_UNKNOWN) {
        int64_t updated = (int64_t)free_count + delta;
        if (updated < 0 || updated > img->data_clusters)
            updated = FSINFO_UNKNOWN;
        write_le32(sector + FSINFO_FREE_OFFSET, (uint32_t)updated);
    }
    if (next_hint != 0)
        write_le32(sector + FSINFO_NEXT_OFFSET, next_hint);
    return image_write(img, offset + FSINFO_FREE_OFFSET, sector + FSINFO_FREE_OFFSET, 8);
}
