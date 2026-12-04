/*
 * update.c - Part 5 (Update): the write and mv commands.
 *
 * write stores a quoted string at an open file's offset, growing the file's
 * cluster chain as needed. mv renames an entry in the cwd or moves it into a
 * directory in the cwd (or the parent, "..").
 */
#include "commands.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define MAX_FILE_SIZE 0xFFFFFFFFull /* DIR_FileSize is 32 bits */

/*
 * Finds the string between the first and last '"' of the input line. The
 * opening quote must start the third token, and only spaces may follow the
 * closing quote. Returns 0 and sets text and len on success.
 */
static int parse_quoted_string(tokenlist *tokens, const char *line, const char **text,
                               size_t *len)
{
    const char *open_quote = strchr(line, '"');
    const char *close_quote = strrchr(line, '"');

    if (tokens->size < 3 || tokens->items[2][0] != '"' || open_quote == close_quote)
        return -1;
    for (const char *p = close_quote + 1; *p != '\0'; p++) {
        if (!isspace((unsigned char)*p))
            return -1;
    }
    *text = open_quote + 1;
    *len = (size_t)(close_quote - open_quote - 1);
    return 0;
}

/*
 * Looks up name in the cwd and checks it is a regular file opened for writing.
 * Returns its open-table entry, or NULL after printing why it cannot be written.
 */
static open_file_t *find_writable_file(filesys_t *fs, const char *name, dir_slot_t *slot)
{
    open_file_t *open_file;
    int found = name_is_valid(name) ? dir_find(&fs->img, fs->cwd_cluster, name, slot) : 0;

    if (found < 0)
        return NULL;
    if (found == 0) {
        fprintf(stderr, "Error: file '%s' does not exist\n", name);
        return NULL;
    }
    if (entry_is_dir(&slot->entry)) {
        fprintf(stderr, "Error: '%s' is a directory\n", name);
        return NULL;
    }
    open_file = oft_find_by_entry(fs->open_files, slot->offset);
    if (open_file == NULL) {
        fprintf(stderr, "Error: file '%s' is not open\n", name);
        return NULL;
    }
    if ((open_file->mode & OFT_MODE_WRITE) == 0) {
        fprintf(stderr, "Error: file '%s' is not open for writing\n", name);
        return NULL;
    }
    return open_file;
}

/*
 * Makes the file's cluster chain long enough to hold `end` bytes. Checks for
 * enough free clusters before allocating any. A file without clusters gets its
 * first one here, and its directory entry is updated to point at it.
 */
static int ensure_capacity(fat32_t *img, dir_slot_t *slot, uint64_t end)
{
    uint32_t needed = (uint32_t)((end + img->cluster_size - 1) / img->cluster_size);
    uint32_t first = entry_cluster(&slot->entry);
    uint32_t have = 0;
    uint32_t last = 0;
    int enough;

    if (first != 0 && fat_chain_length(img, first, &have, &last) < 0)
        return -1;
    if (have >= needed)
        return 0;

    enough = fat_has_free(img, needed - have);
    if (enough <= 0) {
        if (enough == 0)
            fprintf(stderr, "Error: not enough free space in the image\n");
        return -1;
    }

    if (first == 0) {
        if (fat_alloc_cluster(img, &first) < 0)
            return -1;
        entry_set_cluster(&slot->entry, first);
        if (dir_write_entry(img, slot->offset, &slot->entry) < 0)
            return -1;
        have = 1;
        last = first;
    }
    while (have < needed) {
        if (fat_extend_chain(img, last, &last) < 0)
            return -1;
        have++;
    }
    return 0;
}

/* Copies len bytes of data into the file's clusters, starting at byte `offset`. */
static int write_file_data(fat32_t *img, uint32_t first, uint32_t offset, const char *data,
                           size_t len)
{
    uint32_t clus = first;
    uint32_t in_cluster = offset % img->cluster_size;

    for (uint32_t i = 0; i < offset / img->cluster_size; i++) {
        if (fat_next_cluster(img, clus, &clus) < 0 || clus == 0)
            return -1;
    }
    while (len > 0) {
        size_t chunk = img->cluster_size - in_cluster;
        if (chunk > len)
            chunk = len;
        if (image_write(img, cluster_offset(img, clus) + in_cluster, data, chunk) < 0)
            return -1;
        data += chunk;
        len -= chunk;
        in_cluster = 0;
        if (len > 0 && (fat_next_cluster(img, clus, &clus) < 0 || clus == 0))
            return -1;
    }
    return 0;
}

/* write [FILENAME] "[STRING]": writes STRING at the file's offset, then advances it. */
void cmd_write(filesys_t *fs, tokenlist *tokens, const char *line)
{
    dir_slot_t slot;
    open_file_t *open_file;
    const char *text;
    size_t len;
    uint64_t end;

    if (tokens->size < 3 || parse_quoted_string(tokens, line, &text, &len) < 0) {
        fprintf(stderr, "Error: usage: write [FILENAME] \"[STRING]\"\n");
        return;
    }
    open_file = find_writable_file(fs, tokens->items[1], &slot);
    if (open_file == NULL || len == 0)
        return;

    end = (uint64_t)open_file->offset + len;
    if (end > MAX_FILE_SIZE) {
        fprintf(stderr, "Error: write would exceed the maximum FAT32 file size\n");
        return;
    }
    if (ensure_capacity(&fs->img, &slot, end) < 0 ||
        write_file_data(&fs->img, entry_cluster(&slot.entry), open_file->offset, text,
                        len) < 0)
        return;

    if (end > slot.entry.file_size)
        slot.entry.file_size = (uint32_t)end;
    entry_touch(&slot.entry);
    if (dir_write_entry(&fs->img, slot.offset, &slot.entry) < 0)
        return;
    open_file->offset = (uint32_t)end;
}

/*
 * Resolves the destination directory "..": the cwd's parent. Returns 0 and its
 * first cluster in *clus, or -1 if the cwd is the root (which has no parent).
 */
static int parent_of_cwd(filesys_t *fs, uint32_t *clus)
{
    dir_slot_t dotdot;
    int found;

    if (fs->cwd_cluster == fs->img.bpb.root_clus) {
        fprintf(stderr, "Error: the root directory has no parent directory\n");
        return -1;
    }
    found = dir_find(&fs->img, fs->cwd_cluster, "..", &dotdot);
    if (found <= 0) {
        if (found == 0)
            fprintf(stderr, "Error: current directory has no '..' entry\n");
        return -1;
    }
    *clus = dir_resolve_cluster(&fs->img, entry_cluster(&dotdot.entry));
    return 0;
}

/* Renames src in place to new_name (which must not exist yet). */
static void rename_entry(filesys_t *fs, dir_slot_t *src, const char *new_name)
{
    const uint8_t deleted = DIR_ENTRY_FREE;

    if (!name_is_valid(new_name)) {
        fprintf(stderr, "Error: '%s' is not a valid name (1-11 letters/digits, no '.')\n",
                new_name);
        return;
    }
    /* Long-name entries no longer describe the file once its short name changes. */
    for (int i = 0; i < src->lfn_count; i++) {
        if (image_write(&fs->img, src->lfn_offsets[i], &deleted, 1) < 0)
            return;
    }
    name_to_raw(new_name, src->entry.name);
    dir_write_entry(&fs->img, src->offset, &src->entry);
}

/*
 * Moves src into the directory starting at target_clus: a copy of the entry
 * is added there first, then the old entry is deleted. A moved directory gets
 * its ".." entry pointed at the new parent.
 */
static void move_entry(filesys_t *fs, dir_slot_t *src, uint32_t target_clus)
{
    fat32_t *img = &fs->img;
    char name[NAME_BUF_LEN];
    dir_slot_t clash;
    uint64_t slot_offset;
    uint32_t last;
    int found;
    int has_slot;

    raw_to_name(src->entry.name, name);
    found = dir_find(img, target_clus, name, &clash);
    if (found < 0)
        return;
    if (found > 0) {
        fprintf(stderr, "Error: '%s' already exists in the destination directory\n", name);
        return;
    }
    has_slot = dir_find_free_slot(img, target_clus, &slot_offset, &last);
    if (has_slot < 0)
        return;
    if (has_slot == 0 && fat_has_free(img, 1) != 1) {
        fprintf(stderr, "Error: not enough free space in the image\n");
        return;
    }

    if (dir_add_entry(img, target_clus, &src->entry, NULL) < 0 ||
        dir_remove_entry(img, src) < 0)
        return;

    if (entry_is_dir(&src->entry)) {
        dir_slot_t dotdot;
        uint32_t moved_clus = entry_cluster(&src->entry);
        /* ".." holds 0 when the parent is the root directory. */
        uint32_t parent = target_clus == img->bpb.root_clus ? 0 : target_clus;

        if (dir_find(img, moved_clus, "..", &dotdot) == 1) {
            entry_set_cluster(&dotdot.entry, parent);
            dir_write_entry(img, dotdot.offset, &dotdot.entry);
        }
    }
}

/*
 * mv [SRC] [DEST]: if DEST is a directory in the cwd (or ".."), SRC moves into
 * it; if DEST does not exist, SRC is renamed to DEST; if DEST is a file, error.
 */
void cmd_mv(filesys_t *fs, tokenlist *tokens, const char *line)
{
    const char *src_name;
    const char *dest_name;
    dir_slot_t src;
    dir_slot_t dest;
    uint32_t target_clus;
    int found;

    (void)line;
    if (tokens->size != 3) {
        fprintf(stderr, "Error: usage: mv [FILENAME/DIRNAME] [NEW_NAME/DIRNAME]\n");
        return;
    }
    src_name = tokens->items[1];
    dest_name = tokens->items[2];

    if (strcmp(src_name, ".") == 0 || strcmp(src_name, "..") == 0) {
        fprintf(stderr, "Error: cannot move '%s'\n", src_name);
        return;
    }
    found = name_is_valid(src_name) ? dir_find(&fs->img, fs->cwd_cluster, src_name, &src) : 0;
    if (found <= 0) {
        if (found == 0)
            fprintf(stderr, "Error: '%s' does not exist\n", src_name);
        return;
    }
    if (oft_find_by_entry(fs->open_files, src.offset) != NULL) {
        fprintf(stderr, "Error: '%s' is open; close it first\n", src_name);
        return;
    }
    if (entry_is_dir(&src.entry) &&
        oft_any_in_dir(fs->open_files, entry_cluster(&src.entry))) {
        fprintf(stderr, "Error: a file inside '%s' is open; close it first\n", src_name);
        return;
    }

    if (strcmp(dest_name, ".") == 0) {
        fprintf(stderr, "Error: '%s' is already in the current directory\n", src_name);
        return;
    }
    if (strcmp(dest_name, "..") == 0) {
        if (parent_of_cwd(fs, &target_clus) == 0)
            move_entry(fs, &src, target_clus);
        return;
    }

    found = name_is_valid(dest_name) ? dir_find(&fs->img, fs->cwd_cluster, dest_name, &dest)
                                     : 0;
    if (found < 0)
        return;
    if (found == 0) {
        rename_entry(fs, &src, dest_name);
        return;
    }
    if (!entry_is_dir(&dest.entry)) {
        fprintf(stderr, "Error: '%s' is a file, not a directory\n", dest_name);
        return;
    }
    if (dest.offset == src.offset) {
        fprintf(stderr, "Error: cannot move '%s' into itself\n", src_name);
        return;
    }
    move_entry(fs, &src, dir_resolve_cluster(&fs->img, entry_cluster(&dest.entry)));
}
