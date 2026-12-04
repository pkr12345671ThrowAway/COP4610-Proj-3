/*
 * create.c - Part 3 (Create): the mkdir and creat commands.
 *
 * Both add a short-name entry to the current working directory. mkdir also
 * allocates a cluster for the new directory and fills in its "." and ".."
 * entries; creat makes an empty file with no clusters (first cluster 0).
 */
#include "commands.h"

#include <stdio.h>
#include <string.h>

/*
 * Checks that name can be created in the cwd: valid, unused, and that enough
 * free clusters exist (`own_clusters` for the new item, plus one if the cwd
 * has to grow). Nothing is written. Returns 0 if creation can go ahead.
 */
static int check_can_create(filesys_t *fs, const char *name, uint32_t own_clusters)
{
    dir_slot_t existing;
    uint64_t slot_offset;
    uint32_t last;
    int found;
    int has_slot;
    int enough;

    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || !name_is_valid(name)) {
        fprintf(stderr, "Error: '%s' is not a valid name (1-11 letters/digits, no '.')\n",
                name);
        return -1;
    }

    found = dir_find(&fs->img, fs->cwd_cluster, name, &existing);
    if (found < 0)
        return -1;
    if (found > 0) {
        fprintf(stderr, "Error: a %s named '%s' already exists\n",
                entry_is_dir(&existing.entry) ? "directory" : "file", name);
        return -1;
    }

    has_slot = dir_find_free_slot(&fs->img, fs->cwd_cluster, &slot_offset, &last);
    if (has_slot < 0)
        return -1;
    enough = fat_has_free(&fs->img, own_clusters + (has_slot ? 0 : 1));
    if (enough < 0)
        return -1;
    if (enough == 0) {
        fprintf(stderr, "Error: not enough free space in the image\n");
        return -1;
    }
    return 0;
}

/* Writes the "." and ".." entries at the start of a new directory's cluster. */
static int write_dot_entries(filesys_t *fs, uint32_t new_clus)
{
    dir_entry_t dots[2];
    uint8_t raw[DIR_NAME_LEN];
    /* ".." holds 0 when the parent is the root directory. */
    uint32_t parent = fs->cwd_cluster == fs->img.bpb.root_clus ? 0 : fs->cwd_cluster;

    name_to_raw(".", raw);
    entry_init(&dots[0], raw, ATTR_DIRECTORY, new_clus);
    name_to_raw("..", raw);
    entry_init(&dots[1], raw, ATTR_DIRECTORY, parent);
    return image_write(&fs->img, cluster_offset(&fs->img, new_clus), dots, sizeof(dots));
}

/* mkdir [DIRNAME]: creates an empty directory in the cwd. */
void cmd_mkdir(filesys_t *fs, tokenlist *tokens, const char *line)
{
    const char *name;
    uint8_t raw[DIR_NAME_LEN];
    dir_entry_t entry;
    uint32_t new_clus;

    (void)line;
    if (tokens->size != 2) {
        fprintf(stderr, "Error: usage: mkdir [DIRNAME]\n");
        return;
    }
    name = tokens->items[1];
    if (check_can_create(fs, name, 1) < 0)
        return;

    /* The new cluster is zero-filled, so every slot after ".." reads as unused. */
    if (fat_alloc_cluster(&fs->img, &new_clus) < 0 || write_dot_entries(fs, new_clus) < 0)
        return;

    name_to_raw(name, raw);
    entry_init(&entry, raw, ATTR_DIRECTORY, new_clus);
    dir_add_entry(&fs->img, fs->cwd_cluster, &entry, NULL);
}

/* creat [FILENAME]: creates a 0-byte file in the cwd. Clusters come later, on write. */
void cmd_creat(filesys_t *fs, tokenlist *tokens, const char *line)
{
    const char *name;
    uint8_t raw[DIR_NAME_LEN];
    dir_entry_t entry;

    (void)line;
    if (tokens->size != 2) {
        fprintf(stderr, "Error: usage: creat [FILENAME]\n");
        return;
    }
    name = tokens->items[1];
    if (check_can_create(fs, name, 0) < 0)
        return;

    name_to_raw(name, raw);
    entry_init(&entry, raw, ATTR_ARCHIVE, 0);
    dir_add_entry(&fs->img, fs->cwd_cluster, &entry, NULL);
}
