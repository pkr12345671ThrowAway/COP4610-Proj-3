/*
 * mount.c - Part 1 (Mounting): setting up the shell state for an image, and
 * the info and exit commands.
 */
#include "commands.h"

#include <stdio.h>
#include <string.h>

/* Mounts the image and starts the shell at the root directory. */
int filesys_init(filesys_t *fs, const char *image_path)
{
    const char *slash = strrchr(image_path, '/');

    memset(fs, 0, sizeof(*fs));
    if (fat32_mount(&fs->img, image_path) < 0)
        return -1;

    fs->image_name = slash != NULL ? slash + 1 : image_path;
    fs->cwd_cluster = fs->img.bpb.root_clus;
    fs->cwd_path[0] = '\0';
    oft_init(fs->open_files);
    fs->running = true;
    return 0;
}

/* Releases everything filesys_init acquired. */
void filesys_shutdown(filesys_t *fs)
{
    oft_init(fs->open_files);
    fat32_unmount(&fs->img);
}

/* info: prints the boot sector values used to navigate the image. */
void cmd_info(filesys_t *fs, tokenlist *tokens, const char *line)
{
    const fat32_t *img = &fs->img;

    (void)line;
    if (tokens->size != 1) {
        fprintf(stderr, "Error: usage: info\n");
        return;
    }
    printf("Position of root cluster: %u\n", img->bpb.root_clus);
    printf("Bytes per sector: %u\n", img->bpb.bytes_per_sec);
    printf("Sectors per cluster: %u\n", img->bpb.sec_per_clus);
    printf("Total clusters in data region: %u\n", img->data_clusters);
    printf("Entries in one FAT: %u\n", img->fat_entries);
    printf("Size of image (bytes): %llu\n", (unsigned long long)img->image_size);
}

/* exit: stops the shell loop; main() then closes the image and frees resources. */
void cmd_exit(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)line;
    if (tokens->size != 1) {
        fprintf(stderr, "Error: usage: exit\n");
        return;
    }
    fs->running = false;
}
