#include "commands.h"
#include <stdio.h>
#include <string.h>

static int free_cluster_chain(fat32_t *img, uint32_t first)
{
    uint32_t length;
    uint32_t last;
    uint32_t clus = first;
    int32_t freed = 0;

    if (first == 0)
        return 0;

    if (fat_chain_length(img, first, &length, &last) < 0)
        return -1;

    while (clus != 0) {
        uint32_t next;

        if (fat_next_cluster(img, clus, &next) < 0 || fat_set(img, clus, FAT_FREE) < 0)
            break;
        freed++;
        clus = next;
    }
    fsinfo_adjust(img, freed, 0);
    return clus == 0 ? 0 : -1;
}


static int has_real_entry(const dir_slot_t *slot, void *ctx)
{
    (void)ctx;
    if (slot->entry.name[0] == '.' &&
        (memcmp(slot->entry.name, ".          ", DIR_NAME_LEN) == 0 ||
         memcmp(slot->entry.name, "..         ", DIR_NAME_LEN) == 0))
        return 0;
    return 1;
}


static int dir_is_empty(fat32_t *img, uint32_t dir_clus)
{
    int result = dir_iterate(img, dir_clus, has_real_entry, NULL);

    if (result < 0)
        return -1;
    return result == 0 ? 1 : 0;
}


static int find_for_delete(filesys_t *fs, const char *name, dir_slot_t *slot)
{
    int found;

    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        fprintf(stderr, "Error: cannot remove '%s'\n", name);
        return 0;
    }
    found = name_is_valid(name) ? dir_find(&fs->img, fs->cwd_cluster, name, slot) : 0;
    if (found == 0)
        fprintf(stderr, "Error: '%s' does not exist\n", name);
    return found;
}


void cmd_rm(filesys_t *fs, tokenlist *tokens, const char *line)
{
    const char *name;
    dir_slot_t slot;

    (void)line;
    if (tokens->size != 2) {
        fprintf(stderr, "Error: usage: rm [FILENAME]\n");
        return;
    }
    name = tokens->items[1];
    if (find_for_delete(fs, name, &slot) <= 0)
        return;
    if (entry_is_dir(&slot.entry)) {
        fprintf(stderr, "Error: '%s' is a directory (use rmdir)\n", name);
        return;
    }
    if (oft_find_by_entry(fs->open_files, slot.offset) != NULL) {
        fprintf(stderr, "Error: file '%s' is open; close it first\n", name);
        return;
    }

    
    if (dir_remove_entry(&fs->img, &slot) < 0)
        return;
    free_cluster_chain(&fs->img, entry_cluster(&slot.entry));
}


void cmd_rmdir(filesys_t *fs, tokenlist *tokens, const char *line)
{
    const char *name;
    dir_slot_t slot;
    uint32_t dir_clus;
    int empty;

    (void)line;
    if (tokens->size != 2) {
        fprintf(stderr, "Error: usage: rmdir [DIRNAME]\n");
        return;
    }
    name = tokens->items[1];
    if (find_for_delete(fs, name, &slot) <= 0)
        return;
    if (!entry_is_dir(&slot.entry)) {
        fprintf(stderr, "Error: '%s' is not a directory\n", name);
        return;
    }

    dir_clus = entry_cluster(&slot.entry);
    if (dir_clus == 0 || dir_clus == fs->img.bpb.root_clus) {
        fprintf(stderr, "Error: '%s' does not point to a removable directory\n", name);
        return;
    }
    if (oft_any_in_dir(fs->open_files, dir_clus)) {
        fprintf(stderr, "Error: a file inside '%s' is open; close it first\n", name);
        return;
    }
    empty = dir_is_empty(&fs->img, dir_clus);
    if (empty < 0)
        return;
    if (empty == 0) {
        fprintf(stderr, "Error: directory '%s' is not empty\n", name);
        return;
    }

    if (dir_remove_entry(&fs->img, &slot) < 0)
        return;
    free_cluster_chain(&fs->img, dir_clus);
}
