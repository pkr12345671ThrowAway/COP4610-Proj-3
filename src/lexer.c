/*
 * lexer.c - Reads a line of user input and splits it into whitespace-separated tokens.
 */
#include "lexer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INPUT_CHUNK 64

/*
 * Reads one line from stdin without its newline. Returns NULL at end of input
 * (or if memory runs out); the caller frees the returned string.
 */
char *get_input(void)
{
    char *buffer = NULL;
    size_t bufsize = 0;
    char line[INPUT_CHUNK];
    bool got_data = false;

    while (fgets(line, sizeof(line), stdin) != NULL) {
        char *newline = strchr(line, '\n');
        size_t addby = newline != NULL ? (size_t)(newline - line) : strlen(line);
        char *grown = realloc(buffer, bufsize + addby + 1);

        got_data = true;
        if (grown == NULL) {
            free(buffer);
            return NULL;
        }
        buffer = grown;
        memcpy(buffer + bufsize, line, addby);
        bufsize += addby;
        buffer[bufsize] = '\0';
        if (newline != NULL)
            break;
    }
    if (!got_data)
        return NULL;

    if (bufsize > 0 && buffer[bufsize - 1] == '\r')
        buffer[--bufsize] = '\0';
    return buffer;
}

tokenlist *new_tokenlist(void)
{
    tokenlist *tokens = malloc(sizeof(tokenlist));

    tokens->size = 0;
    tokens->items = malloc(sizeof(char *));
    tokens->items[0] = NULL; /* keep the list NULL-terminated */
    return tokens;
}

void add_token(tokenlist *tokens, char *item)
{
    size_t i = tokens->size;

    tokens->items = realloc(tokens->items, (i + 2) * sizeof(char *));
    tokens->items[i] = malloc(strlen(item) + 1);
    tokens->items[i + 1] = NULL;
    strcpy(tokens->items[i], item);
    tokens->size += 1;
}

tokenlist *get_tokens(char *input)
{
    char *buf = malloc(strlen(input) + 1);
    tokenlist *tokens = new_tokenlist();
    char *tok;

    strcpy(buf, input);
    tok = strtok(buf, " \t");
    while (tok != NULL) {
        add_token(tokens, tok);
        tok = strtok(NULL, " \t");
    }
    free(buf);
    return tokens;
}

void free_tokens(tokenlist *tokens)
{
    for (size_t i = 0; i < tokens->size; i++)
        free(tokens->items[i]);
    free(tokens->items);
    free(tokens);
}
