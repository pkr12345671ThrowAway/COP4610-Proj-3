/*
 * commands.h - One function per shell command.
 *
 * Every command receives the shell state, the input split into tokens, and the
 * raw input line (write needs it to read a quoted string that contains spaces).
 */
#pragma once

#include "filesys.h"
#include "lexer.h"

typedef void (*command_fn)(filesys_t *fs, tokenlist *tokens, const char *line);

/* Part 1: Mounting (mount.c) */
void cmd_info(filesys_t *fs, tokenlist *tokens, const char *line);
void cmd_exit(filesys_t *fs, tokenlist *tokens, const char *line);

/* Part 2: Navigation (navigation.c) */
void cmd_cd(filesys_t *fs, tokenlist *tokens, const char *line);
void cmd_ls(filesys_t *fs, tokenlist *tokens, const char *line);

/* Part 3: Create (create.c) */
void cmd_mkdir(filesys_t *fs, tokenlist *tokens, const char *line);
void cmd_creat(filesys_t *fs, tokenlist *tokens, const char *line);

/* Part 4: Read (read.c) */
void cmd_open(filesys_t *fs, tokenlist *tokens, const char *line);
void cmd_close(filesys_t *fs, tokenlist *tokens, const char *line);
void cmd_lsof(filesys_t *fs, tokenlist *tokens, const char *line);
void cmd_lseek(filesys_t *fs, tokenlist *tokens, const char *line);
void cmd_read(filesys_t *fs, tokenlist *tokens, const char *line);

/* Part 5: Update (update.c) */
void cmd_write(filesys_t *fs, tokenlist *tokens, const char *line);
void cmd_mv(filesys_t *fs, tokenlist *tokens, const char *line);

/* Part 6: Delete (delete.c) */
void cmd_rm(filesys_t *fs, tokenlist *tokens, const char *line);
void cmd_rmdir(filesys_t *fs, tokenlist *tokens, const char *line);
