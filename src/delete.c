/*
 * delete.c - Part 6 (Delete): the rm and rmdir commands.
 * Owner: Luis Dominguez. Not implemented yet.
 *
 * Helpers available: dir_find() to locate the entry, dir_remove_entry() to mark
 * it (and its long-name entries) deleted, fat_get()/fat_set() to free the
 * cluster chain (set each entry to FAT_FREE), fsinfo_adjust(img, +freed, 0) to
 * keep the free count right, oft_find_by_entry()/oft_any_in_dir() for open files.
 */
#include "commands.h"

#include <stdio.h>

void cmd_rm(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)fs;
    (void)tokens;
    (void)line;
    fprintf(stderr, "Error: rm is not implemented yet\n");
}

void cmd_rmdir(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)fs;
    (void)tokens;
    (void)line;
    fprintf(stderr, "Error: rmdir is not implemented yet\n");
}
