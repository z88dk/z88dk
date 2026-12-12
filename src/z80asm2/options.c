//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "../config.h"
#include "errors.h"
#include "expr.h"
#include "options.h"
#include "utils.h"
#include "utlist.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Options g_options;

//-----------------------------------------------------------------------------
// version
//-----------------------------------------------------------------------------
#define TITLE           "Z80 Macro Assembler " Z88DK_VERSION
#define COPYRIGHT		"Paulo Custodio 2011-2026"
#define COPYRIGHT_MSG	TITLE "\n(c) " COPYRIGHT

static void exit_copyright(void) {
    printf("%s\n", COPYRIGHT_MSG);
    exit(EXIT_SUCCESS);
}

//-----------------------------------------------------------------------------
// help
//-----------------------------------------------------------------------------
static void exit_help(void) {
    printf("%s\n", COPYRIGHT_MSG);
    printf("\n");
    printf("Usage: z88dk-z80asm [options] files...\n");
    printf("\n");
    printf("Help Options:\n");
    printf("  -h                    Show help options\n");
    printf("  -v                    Be verbose\n");
    printf("\n");
    printf("Preprocessor Options:\n");
    printf("  -IXIY                 Swap IX and IY registers\n");
    printf("  -I[=]DIR              Add directory to include search path\n");
    printf("  -D[=]SYMBOL[=VALUE]   Define a static symbol in decimal or hex\n");
    printf("  -ucase                Convert identifiers to upper case\n");
    printf("  -raw-strings          Double-quoted strings may include any character\n");
    printf("                        except double quotes\n");

    exit(EXIT_SUCCESS);
}

static void exit_invalid_option(const char* arg) {
    fprintf(stderr, "%s: Invalid option '%s'\n", get_progname(), arg);
    fprintf(stderr, "Type '%s -h' for more information\n", get_progname());
    exit(EXIT_FAILURE);
}

//-----------------------------------------------------------------------------
// file entry linked list
//-----------------------------------------------------------------------------
static void parse_option(const char* arg, const char* filename, int line_num);
static void add_list_file(FileEntry** head, const char* list_filename,
                          FileEntry** stack);

static void add_file_entry(FileEntry** head, const char* filename,
                           FileEntry** stack) {
    // ignore empty filename
    if (filename == NULL || *filename == '\0') {
        return;
    }

    // recursively add files from list files starting with '@'
    if (filename[0] == '@') {
        filename++;
        while (ascii_isspace(*filename)) {
            filename++;
        }

        // detect circular references in list files
        FileEntry* f = NULL;
        DL_FOREACH(*stack, f) {
            if (strcmp(f->filename, filename) == 0) {
                error("%s: Circular reference detected in list files: '%s'\n",
                      get_progname(), filename);
                exit(EXIT_FAILURE);
            }
        }

        // add file to stack to detect circular references
        f = xnew(FileEntry);
        f->filename = filename;
        DL_APPEND(*stack, f);

        add_list_file(head, filename, stack);

        // remove file from stack
        DL_DELETE(*stack, f);
        xfree(f);
        return;
    }

    // regular file entry
    if (g_options.verbose) {
        printf("Add input file: %s\n", filename);
    }

    FileEntry* entry = xnew(FileEntry);
    entry->filename = spool_add(filename);
    DL_APPEND(*head, entry);
}

static void add_list_file(FileEntry** head, const char* list_filename,
                          FileEntry** stack) {
    FILE* fp = fopen(list_filename, "rb");
    if (fp == NULL) {
        error("%s: Cannot open list file '%s'\n", get_progname(), list_filename);
        exit(EXIT_FAILURE);
    }

    char line[MAX_SOURCE_FILE_PATH];
    int line_num = 0;
    while (fgets(line, sizeof(line), fp)) {
        line_num++;

        // advance past leading whitespace
        char* filename = line;
        while (ascii_isspace(*filename)) {
            filename++;
        }

        // ignore comment lines starting with '#' or ';' from list files
        if (filename[0] == '#' || filename[0] == ';') {
            continue;
        }

        // remove trailing blanks (newline, carriage return or whitespace)
        size_t len = strlen(filename);
        while (len > 0 && ascii_isspace(filename[len - 1])) {
            filename[len - 1] = '\0';
            len--;
        }

        // if filename starts with a '-', treat it as an option
        if (filename[0] == '-') {
            parse_option(filename, list_filename, line_num);
            continue;
        }

        // if filename is empty after trimming, skip it
        if (filename[0] == '\0') {
            continue;
        }

        // add file entry, recursively adding files from list files starting with '@'
        add_file_entry(head, filename, stack);
    }
    fclose(fp);
}

//-----------------------------------------------------------------------------
// -D defines and expressions
//-----------------------------------------------------------------------------
static void parse_define(const char* arg, const char* filename, int line_num) {
    // scan the input string for a symbol name and an optional value
    Token* expr_tokens = NULL;
    if (!scan_text(&expr_tokens, arg, filename, line_num)) {
        // error message already printed
        tokens_free_all(&expr_tokens);
        return;
    }

    // need identifier as the first token
    if (expr_tokens == NULL || expr_tokens->type != TK_IDENT) {
        error_at_filename(filename, line_num,
                          "Variable name expected, got '%s'", arg);
        tokens_free_all(&expr_tokens);
        return;
    }
    const char* symbol_name = expr_tokens->value.str_value;

    // if no '=' is provided, define as 1
    Token* second_token = expr_tokens->next;
    if (second_token == NULL || second_token->type == TK_EOL) {
        // no value provided, define as 1
        const_symbols_add(&g_options.defines, symbol_name, 1, filename, line_num);
        tokens_free_all(&expr_tokens);
        return;
    }

    // second token must be '=' and third token must be start of expression
    Token* third_token = second_token->next;
    if (second_token->type != TK_EQUAL || third_token == NULL) {
        error_at_filename(filename, line_num,
                          "Éxpected '=' expr, got '%s'", arg);
        tokens_free_all(&expr_tokens);
        return;
    }

    // parse expression
    const Token* cur_token = third_token;
    Expr* expr = expr_new();
    if (!expr_parse_tokens(expr, &cur_token, false)) {
        // error message already printed
        expr_free(expr);
        tokens_free_all(&expr_tokens);
        return;
    }

    // expression must be fully consumed
    if (cur_token != NULL && cur_token->type != TK_EOL) {
        error_at_filename(filename, line_num,
                          "Extra tokens after expression: '%s'", cur_token->text);
        expr_free(expr);
        tokens_free_all(&expr_tokens);
        return;
    }

    // evaluate expression
    int value = 0;
    if (!expr_eval_const(expr, g_options.defines, &value)) {
        // error message already printed
        expr_free(expr);
        tokens_free_all(&expr_tokens);
        return;
    }
    expr_free(expr);
    tokens_free_all(&expr_tokens);

    // add will report error if symbol already exists
    const_symbols_add(&g_options.defines, symbol_name, value, filename, line_num);
}

//-----------------------------------------------------------------------------
// parsing
//-----------------------------------------------------------------------------
static void parse_option(const char* arg, const char* filename, int line_num) {
    if (strncmp(arg, "-D", 2) == 0 && arg[2] != '\0') {
        parse_define(&arg[2], filename, line_num);
    }
    else if (strncmp(arg, "-d", 2) == 0 && arg[2] != '\0') {
        g_options.dump_level = atoi(&arg[2]);
        g_options.verbose = true;
    }
    else if (strcmp(arg, "-IXIY") == 0) {
        g_options.swap_ixiy = true;
    }
    else if (strncmp(arg, "-I", 2) == 0 && arg[2] != '\0') {
        FileEntry* entry = xnew(FileEntry);
        entry->filename = spool_add(&arg[2]);
        DL_APPEND(g_options.includes, entry);
    }
    else if (strcmp(arg, "-raw-strings") == 0) {
        g_options.raw_strings = true;
    }
    else if (strcmp(arg, "-ucase") == 0) {
        g_options.ucase_ident = true;
    }
    else if (strcmp(arg, "-v") == 0) {
        g_options.verbose = true;
    }
    else if (strcmp(arg, "-h") == 0) {
        exit_help();
    }
    else {
        exit_invalid_option(arg);
    }
}

bool parse_args(int argc, char* argv[]) {
    const char* progname = file_basename(argv[0]);
    save_progname(progname);

    if (argc < 2) {
        exit_copyright();
    }

    // search for -d and -v upfront
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0 || strncmp(argv[i], "-d", 2) == 0) {
            parse_option(argv[i], "<command line>", 0);
        }
    }

    if (g_options.verbose || g_options.dump_level > 0) {
        printf("%s\n", TITLE);

        // show command line
        printf("%% %s", progname);
        for (int i = 1; i < argc; i++) {
            printf(" %s", argv[i]);
        }
        printf("\n");
    }

    // process command line arguments in turn
    bool seen_dash_dash = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--") == 0) {
            seen_dash_dash = true;
            continue;
        }

        if (!seen_dash_dash && argv[i][0] == '-') {
            parse_option(argv[i], "<command line>", 0);
        }
        else {
            FileEntry* stack = NULL;
            add_file_entry(&g_options.files, argv[i], &stack);
        }
    }

    return true;
}

//-----------------------------------------------------------------------------
// Dumping
//-----------------------------------------------------------------------------
void dump_args(FILE* fp) {
    fprintf(fp, "Command line arguments:\n");
    fprintf(fp, "  Verbose: %s\n", g_options.verbose ? "true" : "false");
    fprintf(fp, "  Upper case identifiers: %s\n",
            g_options.ucase_ident ? "true" : "false");
    fprintf(fp, "  Raw strings: %s\n", g_options.raw_strings ? "true" : "false");
    fprintf(fp, "  Swap IX and IY: %s\n", g_options.swap_ixiy ? "true" : "false");
    fprintf(fp, "  Dump level: %d\n", g_options.dump_level);

    if (g_options.defines != NULL) {
        ConstSymbol* sym, * tmp;
        fprintf(fp, "  Defines:\n");
        HASH_ITER(hh, g_options.defines, sym, tmp) {
            fprintf(fp, "    %s = %s\n", sym->name, format_number(sym->value));
        }
    }

    if (g_options.includes != NULL) {
        FileEntry* entry = NULL;
        fprintf(fp, "  Include directories:\n");
        DL_FOREACH(g_options.includes, entry) {
            fprintf(fp, "    %s\n", entry->filename);
        }
    }

    if (g_options.files != NULL) {
        FileEntry* entry = NULL;
        fprintf(fp, "Files:\n");
        DL_FOREACH(g_options.files, entry) {
            fprintf(fp, "  %s\n", entry->filename);
        }
    }
}
