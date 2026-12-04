/*
 * fat32.h - Low-level access to a FAT32 image file.
 *
 * Holds the parsed BIOS Parameter Block (BPB), raw byte I/O on the image,
 * cluster arithmetic, and File Allocation Table (FAT) reads/writes/allocation.
 * Every other module goes through these functions to touch the image.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define FAT_ENTRY_MASK   0x0FFFFFFFu /* only the low 28 bits of a FAT entry are used */
#define FAT_EOC_MIN      0x0FFFFFF8u /* values >= this mark end of a cluster chain */
#define FAT_EOC          0x0FFFFFFFu /* value written to mark end of chain */
#define FAT_FREE         0x00000000u /* unallocated cluster */

#define FSINFO_UNKNOWN   0xFFFFFFFFu /* "unknown" value for FSInfo free count / hint */

/* Fields of the boot sector (BPB) needed to navigate the image. */
typedef struct {
    uint16_t bytes_per_sec; /* BPB_BytsPerSec */
    uint8_t sec_per_clus;   /* BPB_SecPerClus */
    uint16_t rsvd_sec_cnt;  /* BPB_RsvdSecCnt */
    uint8_t num_fats;       /* BPB_NumFATs */
    uint32_t tot_sec32;     /* BPB_TotSec32 */
    uint32_t fat_sz32;      /* BPB_FATSz32: sectors in one FAT */
    uint32_t root_clus;     /* BPB_RootClus */
    uint16_t fs_info;       /* BPB_FSInfo: sector of the FSInfo structure */
} bpb_t;

/* An opened (mounted) image plus values derived from its BPB. */
typedef struct {
    FILE *fp;
    bpb_t bpb;
    uint32_t first_data_sector; /* first sector of the data region */
    uint32_t data_clusters;     /* total clusters in the data region */
    uint32_t fat_entries;       /* number of 32-bit entries in one FAT */
    uint32_t max_cluster;       /* one past the highest usable cluster number */
    uint32_t cluster_size;      /* bytes per cluster */
    uint64_t image_size;        /* size of the volume in bytes */
} fat32_t;

/* Mounting */
int fat32_mount(fat32_t *img, const char *path);
void fat32_unmount(fat32_t *img);

/* Raw byte I/O at an absolute offset in the image. Return 0 on success, -1 on error. */
int image_read(fat32_t *img, uint64_t offset, void *buf, size_t len);
int image_write(fat32_t *img, uint64_t offset, const void *buf, size_t len);

/* Cluster helpers */
bool cluster_is_valid(const fat32_t *img, uint32_t clus);
bool cluster_is_eoc(uint32_t fat_value);
uint64_t cluster_offset(const fat32_t *img, uint32_t clus);

/* FAT access. All writes update every FAT copy. */
int fat_get(fat32_t *img, uint32_t clus, uint32_t *value);
int fat_set(fat32_t *img, uint32_t clus, uint32_t value);
int fat_next_cluster(fat32_t *img, uint32_t clus, uint32_t *next);
int fat_chain_length(fat32_t *img, uint32_t first, uint32_t *length, uint32_t *last);
int fat_has_free(fat32_t *img, uint32_t needed);
int fat_alloc_cluster(fat32_t *img, uint32_t *out);
int fat_extend_chain(fat32_t *img, uint32_t last, uint32_t *out);
int fsinfo_adjust(fat32_t *img, int32_t delta, uint32_t next_hint);
