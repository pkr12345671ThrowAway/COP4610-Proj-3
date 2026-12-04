/*
 * main.c - Entry point: mounts the image named in argv[1], then runs the shell
 * loop that reads commands and dispatches them to their command functions.
 */
#include "commands.h"
#include "filesys.h"
#include "lexer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    command_fn run;
} command_t;

static const command_t COMMANDS[] = {
    {"info", cmd_info},   {"exit", cmd_exit},   {"cd", cmd_cd},       {"ls", cmd_ls},
    {"mkdir", cmd_mkdir}, {"creat", cmd_creat}, {"open", cmd_open},   {"close", cmd_close},
    {"lsof", cmd_lsof},   {"lseek", cmd_lseek}, {"read", cmd_read},   {"write", cmd_write},
    {"mv", cmd_mv},       {"rm", cmd_rm},       {"rmdir", cmd_rmdir},
};

#define NUM_COMMANDS (sizeof(COMMANDS) / sizeof(COMMANDS[0]))

/* Prints [NAME_OF_IMAGE]/[PATH_IN_IMAGE]/> */
static void print_prompt(const filesys_t *fs)
{
    printf("%s%s/> ", fs->image_name, fs->cwd_path);
    fflush(stdout);
}

static void dispatch(filesys_t *fs, tokenlist *tokens, const char *line)
{
    for (size_t i = 0; i < NUM_COMMANDS; i++) {
        if (strcmp(tokens->items[0], COMMANDS[i].name) == 0) {
            COMMANDS[i].run(fs, tokens, line);
            return;
        }
    }
    fprintf(stderr, "Error: unknown command '%s'\n", tokens->items[0]);
}

static void run_shell(filesys_t *fs)
{
    while (fs->running) {
        char *input;
        tokenlist *tokens;

        print_prompt(fs);
        input = get_input();
        if (input == NULL) { /* end of input behaves like exit */
            printf("\n");
            break;
        }
        tokens = get_tokens(input);
        if (tokens->size > 0)
            dispatch(fs, tokens, input);
        free_tokens(tokens);
        free(input);
    }
}

int main(int argc, char *argv[])
{
    static filesys_t fs; /* static: the open file table makes this too big for the stack */

    if (argc != 2) {
        fprintf(stderr, "Usage: %s [FAT32 image]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (filesys_init(&fs, argv[1]) < 0)
        return EXIT_FAILURE;

    run_shell(&fs);
    filesys_shutdown(&fs);
    return EXIT_SUCCESS;
}
