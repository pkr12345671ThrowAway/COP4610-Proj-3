/*
 * openfile.c - Lookups on the open file table shared by the read and update commands.
 */
#include "openfile.h"

#include <string.h>

void oft_init(open_file_t table[MAX_OPEN_FILES])
{
    memset(table, 0, sizeof(open_file_t) * MAX_OPEN_FILES);
}

/* Returns the open-table entry for the file whose directory entry is at entry_offset. */
open_file_t *oft_find_by_entry(open_file_t table[MAX_OPEN_FILES], uint64_t entry_offset)
{
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (table[i].in_use && table[i].entry_offset == entry_offset)
            return &table[i];
    }
    return NULL;
}

/* True if any open file lives directly inside the directory starting at dir_cluster. */
bool oft_any_in_dir(const open_file_t table[MAX_OPEN_FILES], uint32_t dir_cluster)
{
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (table[i].in_use && table[i].dir_cluster == dir_cluster)
            return true;
    }
    return false;
}
