#include "commands.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// Parses a non-negative decimal number that fits in 32 bits.
 // Returns 0 and sets *out on success, -1 if text is not such a number.
static int parse_u32(const char *text, uint32_t *out)
{
    char *end;
    unsigned long long value;

    if (!isdigit((unsigned char)text[0]))
        return -1;
    errno = 0;
    value = strtoull(text, &end, 10);
    if (errno != 0 || *end != '\0' || value > 0xFFFFFFFFull)
        return -1;
    *out = (uint32_t)value;
    return 0;
}

// Turns a FLAGS argument into OFT_MODE_* bits. Returns 0 for an invalid flag. 
static int parse_mode(const char *flag)
{
    if (strcmp(flag, "-r") == 0)
        return OFT_MODE_READ;
    if (strcmp(flag, "-w") == 0)
        return OFT_MODE_WRITE;
    if (strcmp(flag, "-rw") == 0 || strcmp(flag, "-wr") == 0)
        return OFT_MODE_READ | OFT_MODE_WRITE;
    return 0;
}

static const char *mode_to_string(int mode)
{
    switch (mode) {
    case OFT_MODE_READ:
        return "-r";
    case OFT_MODE_WRITE:
        return "-w";
    default:
        return "-rw";
    }
}

 //Looks up a regular file in the cwd. Returns 1 and fills *slot if it exists,
 // 0 after printing an error if it does not (or is a directory), -1 on I/O error.
static int find_file_in_cwd(filesys_t *fs, const char *name, dir_slot_t *slot)
{
    int found = name_is_valid(name) ? dir_find(&fs->img, fs->cwd_cluster, name, slot) : 0;

    if (found < 0)
        return -1;
    if (found == 0) {
        fprintf(stderr, "Error: file '%s' does not exist\n", name);
        return 0;
    }
    if (entry_is_dir(&slot->entry)) {
        fprintf(stderr, "Error: '%s' is a directory\n", name);
        return 0;
    }
    return 1;
}


 // Finds the open-table entry for a file in the cwd, printing an error if the
 //file does not exist or is not open. Fills *slot with its directory entry.
 
static open_file_t *find_open_file(filesys_t *fs, const char *name, dir_slot_t *slot)
{
    open_file_t *open_file;

    if (find_file_in_cwd(fs, name, slot) <= 0)
        return NULL;
    open_file = oft_find_by_entry(fs->open_files, slot->offset);
    if (open_file == NULL)
        fprintf(stderr, "Error: file '%s' is not open\n", name);
    return open_file;
}

static open_file_t *oft_free_entry(open_file_t table[MAX_OPEN_FILES])
{
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (!table[i].in_use)
            return &table[i];
    }
    return NULL;
}

//open [FILENAME] [FLAGS]: adds a file in the cwd to the open file table at offset 0.
void cmd_open(filesys_t *fs, tokenlist *tokens, const char *line)
{
    dir_slot_t slot;
    open_file_t *open_file;
    int mode;

    (void)line;
    if (tokens->size != 3) {
        fprintf(stderr, "Error: usage: open [FILENAME] [-r|-w|-rw|-wr]\n");
        return;
    }
    mode = parse_mode(tokens->items[2]);
    if (mode == 0) {
        fprintf(stderr, "Error: invalid mode '%s' (use -r, -w, -rw or -wr)\n",
                tokens->items[2]);
        return;
    }
    if (find_file_in_cwd(fs, tokens->items[1], &slot) <= 0)
        return;
    if (oft_find_by_entry(fs->open_files, slot.offset) != NULL) {
        fprintf(stderr, "Error: file '%s' is already open\n", tokens->items[1]);
        return;
    }
    open_file = oft_free_entry(fs->open_files);
    if (open_file == NULL) {
        fprintf(stderr, "Error: too many open files (at most %d)\n", MAX_OPEN_FILES);
        return;
    }

    memset(open_file, 0, sizeof(*open_file));
    open_file->in_use = true;
    raw_to_name(slot.entry.name, open_file->name);
    open_file->mode = mode;
    open_file->offset = 0;
    open_file->dir_cluster = fs->cwd_cluster;
    open_file->entry_offset = slot.offset;
    strcpy(open_file->path, fs->cwd_path[0] == '\0' ? "/" : fs->cwd_path);
}

//close [FILENAME]: removes a file in the cwd from the open file table. 
void cmd_close(filesys_t *fs, tokenlist *tokens, const char *line)
{
    dir_slot_t slot;
    open_file_t *open_file;

    (void)line;
    if (tokens->size != 2) {
        fprintf(stderr, "Error: usage: close [FILENAME]\n");
        return;
    }
    open_file = find_open_file(fs, tokens->items[1], &slot);
    if (open_file != NULL)
        memset(open_file, 0, sizeof(*open_file));
}

//lsof: lists the index, name, mode, offset and path of every open file. 
void cmd_lsof(filesys_t *fs, tokenlist *tokens, const char *line)
{
    int shown = 0;

    (void)line;
    if (tokens->size != 1) {
        fprintf(stderr, "Error: usage: lsof\n");
        return;
    }
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        const open_file_t *f = &fs->open_files[i];

        if (!f->in_use)
            continue;
        if (shown++ == 0)
            printf("%-6s %-12s %-5s %-10s %s\n", "INDEX", "NAME", "MODE", "OFFSET", "PATH");
        printf("%-6d %-12s %-5s %-10u %s\n", i, f->name, mode_to_string(f->mode), f->offset,
               f->path);
    }
    if (shown == 0)
        printf("No files are currently open.\n");
}

// lseek [FILENAME] [OFFSET]: sets an open file's offset (at most its size). 
void cmd_lseek(filesys_t *fs, tokenlist *tokens, const char *line)
{
    dir_slot_t slot;
    open_file_t *open_file;
    uint32_t offset;

    (void)line;
    if (tokens->size != 3) {
        fprintf(stderr, "Error: usage: lseek [FILENAME] [OFFSET]\n");
        return;
    }
    if (parse_u32(tokens->items[2], &offset) < 0) {
        fprintf(stderr, "Error: '%s' is not a valid offset\n", tokens->items[2]);
        return;
    }
    open_file = find_open_file(fs, tokens->items[1], &slot);
    if (open_file == NULL)
        return;
    if (offset > slot.entry.file_size) {
        fprintf(stderr, "Error: offset %u is larger than the file size (%u bytes)\n", offset,
                slot.entry.file_size);
        return;
    }
    open_file->offset = offset;
}


  //Copies len bytes starting at byte `offset` of the file whose chain starts at
 // `first` into buf. The caller makes sure offset + len is within the file.
 
static int read_file_data(fat32_t *img, uint32_t first, uint32_t offset, uint8_t *buf,
                          uint32_t len)
{
    uint32_t clus = first;
    uint32_t in_cluster = offset % img->cluster_size;

    for (uint32_t i = 0; i < offset / img->cluster_size; i++) {
        if (fat_next_cluster(img, clus, &clus) < 0 || clus == 0)
            goto corrupt;
    }
    while (len > 0) {
        uint32_t chunk = img->cluster_size - in_cluster;

        if (chunk > len)
            chunk = len;
        if (!cluster_is_valid(img, clus))
            goto corrupt;
        if (image_read(img, cluster_offset(img, clus) + in_cluster, buf, chunk) < 0)
            return -1;
        buf += chunk;
        len -= chunk;
        in_cluster = 0;
        if (len > 0 && (fat_next_cluster(img, clus, &clus) < 0 || clus == 0))
            goto corrupt;
    }
    return 0;

corrupt:
    fprintf(stderr, "Error: file is shorter than its directory entry says\n");
    return -1;
}

// read [FILENAME] [SIZE]: prints up to SIZE bytes from the file's offset, then advances it. 
void cmd_read(filesys_t *fs, tokenlist *tokens, const char *line)
{
    dir_slot_t slot;
    open_file_t *open_file;
    uint32_t size;
    uint32_t avail;
    uint8_t *buf;

    (void)line;
    if (tokens->size != 3) {
        fprintf(stderr, "Error: usage: read [FILENAME] [SIZE]\n");
        return;
    }
    if (parse_u32(tokens->items[2], &size) < 0) {
        fprintf(stderr, "Error: '%s' is not a valid size\n", tokens->items[2]);
        return;
    }
    open_file = find_open_file(fs, tokens->items[1], &slot);
    if (open_file == NULL)
        return;
    if ((open_file->mode & OFT_MODE_READ) == 0) {
        fprintf(stderr, "Error: file '%s' is not open for reading\n", tokens->items[1]);
        return;
    }

    avail = open_file->offset < slot.entry.file_size
                ? slot.entry.file_size - open_file->offset : 0;
    if (size > avail)
        size = avail; 
    if (size == 0) {
        printf("\n");
        return;
    }

    buf = malloc(size);
    if (buf == NULL) {
        fprintf(stderr, "Error: out of memory\n");
        return;
    }
    if (read_file_data(&fs->img, entry_cluster(&slot.entry), open_file->offset, buf, size) == 0) {
        fwrite(buf, 1, size, stdout);
        printf("\n");
        open_file->offset += size;
    }
    free(buf);
}
//so far good, everything should work perfectly and hoping it does!!
