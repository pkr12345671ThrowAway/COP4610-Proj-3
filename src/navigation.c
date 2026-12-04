/*
 * navigation.c - Part 2 (Navigation): the cd and ls commands.
 * Owner: Luis Dominguez. Not implemented yet.
 *
 * Helpers available (see dir.h, filesys.h):
 *   dir_find(&fs->img, fs->cwd_cluster, name, &slot)  - look up a name in the cwd
 *   dir_iterate(&fs->img, fs->cwd_cluster, visit, ctx) - visit every entry (for ls)
 *   raw_to_name(slot->entry.name, buf)                 - printable name of an entry
 *   entry_is_dir(), entry_cluster(), dir_resolve_cluster() (".." of 0 means root)
 * cd must keep fs->cwd_cluster and fs->cwd_path ("" at root, "/A/B" below it) in step.
 */
#include "commands.h"

#include <stdio.h>

void cmd_cd(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)fs;
    (void)tokens;
    (void)line;
    fprintf(stderr, "Error: cd is not implemented yet\n");
}

void cmd_ls(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)fs;
    (void)tokens;
    (void)line;
    fprintf(stderr, "Error: ls is not implemented yet\n");
}
