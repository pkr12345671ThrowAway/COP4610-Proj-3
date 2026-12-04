/*
 * read.c - Part 4 (Read): the open, close, lsof, lseek and read commands.
 * Owner: Luis Dominguez. Not implemented yet.
 *
 * The open file table is fs->open_files (see openfile.h). write and mv find
 * open files with oft_find_by_entry(), so open must fill in at least:
 *   in_use = true, name, mode (OFT_MODE_READ / OFT_MODE_WRITE bits), offset = 0,
 *   dir_cluster = fs->cwd_cluster, entry_offset = slot.offset (from dir_find),
 *   path = fs->cwd_path.
 * read can follow a file's clusters with fat_next_cluster() and cluster_offset().
 */
#include "commands.h"

#include <stdio.h>

void cmd_open(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)fs;
    (void)tokens;
    (void)line;
    fprintf(stderr, "Error: open is not implemented yet\n");
}

void cmd_close(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)fs;
    (void)tokens;
    (void)line;
    fprintf(stderr, "Error: close is not implemented yet\n");
}

void cmd_lsof(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)fs;
    (void)tokens;
    (void)line;
    fprintf(stderr, "Error: lsof is not implemented yet\n");
}

void cmd_lseek(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)fs;
    (void)tokens;
    (void)line;
    fprintf(stderr, "Error: lseek is not implemented yet\n");
}

void cmd_read(filesys_t *fs, tokenlist *tokens, const char *line)
{
    (void)fs;
    (void)tokens;
    (void)line;
    fprintf(stderr, "Error: read is not implemented yet\n");
}
