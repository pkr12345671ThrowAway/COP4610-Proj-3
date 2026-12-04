//This is the navigation section
#include "commands.h"
#include <stdio.h>
#include <string.h>

/* Drops the last "/NAME" component of the cwd path ("/A/B" -> "/A", "/A" -> ""). */
static void path_pop(char *path)
{
    char *slash = strrchr(path, '/');

    if (slash != NULL)
        *slash = '\0';
}

/* Appends "/NAME" to the cwd path. Returns -1 if the path would not fit. */
static int path_push(char *path, const char *name)
{
    size_t used = strlen(path);
    size_t need = strlen(name) + 1; 
    if (used + need + 1 > FS_PATH_MAX) {
        fprintf(stderr, "Error: path is too long\n");
        return -1;
    }
    path[used] = '/';
    strcpy(path + used + 1, name);
    return 0;
}

void cmd_cd(filesys_t *fs, tokenlist *tokens, const char *line)
{
    const char *name;
    dir_slot_t slot;
    char printable[NAME_BUF_LEN];
    int found;

    (void)line;
    if (tokens->size != 2) {
        fprintf(stderr, "Error: usage: cd [DIRNAME]\n");
        return;
    }
    name = tokens->items[1];

    if (strcmp(name, ".") == 0)
        return;
    if (strcmp(name, "..") == 0) {
       
        if (fs->cwd_cluster == fs->img.bpb.root_clus) {
            fprintf(stderr, "Error: already at the root directory\n");
            return;
        }
        if (dir_find(&fs->img, fs->cwd_cluster, "..", &slot) != 1) {
            fprintf(stderr, "Error: current directory has no '..' entry\n");
            return;
        }
        fs->cwd_cluster = dir_resolve_cluster(&fs->img, entry_cluster(&slot.entry));
        path_pop(fs->cwd_path);
        return;
    }

    found = name_is_valid(name) ? dir_find(&fs->img, fs->cwd_cluster, name, &slot) : 0;
    if (found < 0)
        return;
    if (found == 0) {
        fprintf(stderr, "Error: directory '%s' does not exist\n", name);
        return;
    }
    if (!entry_is_dir(&slot.entry)) {
        fprintf(stderr, "Error: '%s' is not a directory\n", name);
        return;
    }
    raw_to_name(slot.entry.name, printable);
    if (path_push(fs->cwd_path, printable) < 0)
        return;
    fs->cwd_cluster = dir_resolve_cluster(&fs->img, entry_cluster(&slot.entry));
}


static int print_entry_name(const dir_slot_t *slot, void *ctx)
{
    char name[NAME_BUF_LEN];

    (void)ctx;
    raw_to_name(slot->entry.name, name);
    printf("%s\n", name);
    return 0;
}


void cmd_ls(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)line;
    if (tokens->size != 1) {
        fprintf(stderr, "Error: usage: ls\n");
        return;
    }
    dir_iterate(&fs->img, fs->cwd_cluster, print_entry_name, NULL);
}
