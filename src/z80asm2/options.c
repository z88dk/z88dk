//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "config.h"
#include "cpu.h"
#include "errors.h"
#include "expr.h"
#include "float.h"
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
#define TOTAL_WIDTH 80
#define COL1_WIDTH  24

static const char* flow_option_description(const char* text) {
    UT_string* str;
    utstring_new(str);
    int col = COL1_WIDTH;
    const char* p = text;
    while (*p) {
        // skip spaces
        while (*p && ascii_isspace(*p)) {
            p++;
        }
        if (!*p) {
            break;
        }

        // find first word
        const char* q = strchr(p, ' ');
        if (q == NULL) {
            utstring_printf(str, "%s", p);  // consume rest of text
            p += strlen(p);
            break;
        }

        int word_len = (int)(q - p);
        if (col > COL1_WIDTH && col + word_len > TOTAL_WIDTH) {
            // need to reflow
            utstring_printf(str, "\n");
            for (int i = 0; i < COL1_WIDTH; i++) {
                utstring_bincpy(str, " ", 1);
            }
            col = COL1_WIDTH;
        }

        // copy word
        utstring_printf(str, "%.*s ", word_len, p);
        col += word_len + 1;
        p = q;
    }

    const char* result = spool_add(utstring_body(str));
    utstring_free(str);
    return result;
}

static void print_option(const char* option, const char* description) {
    printf("  %s", option);
    int col = 2 + (int)strlen(option);
    if (col >= COL1_WIDTH) {
        printf("\n");
        col = 0;
    }
    for (int i = col; i < COL1_WIDTH; i++) {
        printf(" ");
    }
    printf("%s\n", flow_option_description(description));
}

static void exit_help(void) {
    UT_string* str;
    utstring_new(str);

    printf("%s\n", COPYRIGHT_MSG);
    printf("\n");
    printf("Usage: z88dk-z80asm [options] files...\n");
    printf("\n");
    printf("Help Options:\n");
    print_option("-h", "Show help options");
    print_option("-v", "Be verbose");
    printf("\n");
    printf("Preprocessor Options:\n");
    print_option("-IXIY",
                 "Swap IX and IY registers");
    print_option("-I[=]DIR",
                 "Add directory to include search path");
    print_option("-D[=]SYMBOL[=EXPR]",
                 "Define a static symbol in decimal or hex");
    print_option("-ucase",
                 "Convert identifiers to upper case");
    print_option("-raw-strings",
                 "Double-quoted strings may include any character except double quotes");
    printf("\n");
    printf("Code Generation Options:\n");

    // cpu option
    utstring_printf(str,
                    "Assemble for the specified CPU, default z80, one of: *, %s",
                    all_cpu_types());
    print_option("-m[=]CPU", utstring_body(str));

    // float option
    utstring_clear(str);
    utstring_printf(str, "Set float format, default genmath, one of: %s",
                    all_float_types());
    print_option("-float[=]FORMAT", utstring_body(str));

    utstring_free(str);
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
        int len = (int)strlen(filename);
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
        const_symbols_add(&g_options.const_symbols, symbol_name, 1, filename, line_num);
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
    ExprEvalContext ctx = { 0 };
    ctx.const_symbols = g_options.const_symbols;
    int value = 0;
    if (!expr_eval(expr, &ctx, &value)) {
        // error message already printed
        expr_free(expr);
        tokens_free_all(&expr_tokens);
        return;
    }

    expr_free(expr);
    tokens_free_all(&expr_tokens);

    // add will report error if symbol already exists
    const_symbols_add(&g_options.const_symbols, symbol_name, value, filename,
                      line_num);
    if (g_options.verbose) {
        printf("Define constant: %s = %s at %s:%d\n",
               symbol_name, format_number(value),
               filename, line_num);
    }
}

//-----------------------------------------------------------------------------
// parsing
//-----------------------------------------------------------------------------
static bool match_optarg(const char* arg, const char* option,
                         const char** optarg) {
    int opt_len = (int)strlen(option);
    if (strncmp(arg, option, opt_len) != 0) {
        return false;       // different prefix
    }

    // skip optional '='
    const char* p = arg + opt_len;
    if (*p == '=') {
        p++;
    }

    if (*p == '\0') {
        return false;       // empty argument
    }

    *optarg = p;
    return true;
}

static bool match_option(const char* arg, const char* option) {
    return strcmp(arg, option) == 0;
}

static void parse_option(const char* arg, const char* filename, int line_num) {
    const char* optarg;
    if (match_option(arg, "-h")) {
        exit_help();
    }
    else if (match_option(arg, "-v")) {
        g_options.verbose = true;
    }
    else if (match_option(arg, "-IXIY")) {
        g_options.swap_ixiy = true;
    }
    else if (match_optarg(arg, "-I", &optarg)) {
        FileEntry* entry = xnew(FileEntry);
        entry->filename = spool_add(optarg);
        DL_APPEND(g_options.includes, entry);
    }
    else if (match_optarg(arg, "-D", &optarg)) {
        parse_define(optarg, filename, line_num);
    }
    else if (match_option(arg, "-ucase")) {
        g_options.ucase_ident = true;
    }
    else if (match_option(arg, "-raw-strings")) {
        g_options.raw_strings = true;
    }
    else if (match_optarg(arg, "-m", &optarg)) {
        CpuType cpu_type = cpu_type_lookup(optarg);
        if (cpu_type == CPU_none) {
            error("Invalid CPU type '%s'", optarg);
        }
        else {
            g_options.cpu_type = cpu_type;
        }
    }
    else if (match_optarg(arg, "-float", &optarg)) {
        FloatType float_type = float_type_lookup(optarg);
        if (float_type == FLOAT_none) {
            error("Invalid FLOAT type '%s'", optarg);
        }
        else {
            g_options.float_type = float_type;
        }
    }
    else if (match_optarg(arg, "-d", &optarg)) {
        g_options.dump_level = atoi(optarg);
        g_options.verbose = true;
    }
    else {
        exit_invalid_option(arg);
    }
}

void init_options(void) {
    g_options.cpu_type = DEFAULT_CPU_TYPE;
    g_options.float_type = DEFAULT_FLOAT_TYPE;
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
            parse_option(argv[i], "<cmd-line>", 0);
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
            parse_option(argv[i], "<cmd-line>", 0);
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
void dump_args(void) {
    printf("Command line arguments:\n");
    printf("  Verbose: %s\n", g_options.verbose ? "true" : "false");
    printf("  Swap IX and IY: %s\n", g_options.swap_ixiy ? "true" : "false");
    printf("  Upper case identifiers: %s\n",
           g_options.ucase_ident ? "true" : "false");
    printf("  Raw strings: %s\n", g_options.raw_strings ? "true" : "false");
    printf("  CPU type: %s\n", cpu_type_to_string(g_options.cpu_type));
    printf("  FLOAT type: %s\n", float_type_to_string(g_options.float_type));
    printf("  Dump level: %d\n", g_options.dump_level);

    if (g_options.const_symbols != NULL) {
        ConstSymbol* sym, * tmp;
        printf("  Constant symbols:\n");
        HASH_ITER(hh, g_options.const_symbols, sym, tmp) {
            printf("    %s = %s (%s:%d)\n",
                   sym->name, format_number(sym->value),
                   sym->filename, sym->line_num);
        }
    }

    if (g_options.includes != NULL) {
        FileEntry* entry = NULL;
        printf("  Include directories:\n");
        DL_FOREACH(g_options.includes, entry) {
            printf("    %s\n", entry->filename);
        }
    }

    if (g_options.files != NULL) {
        FileEntry* entry = NULL;
        printf("Files:\n");
        DL_FOREACH(g_options.files, entry) {
            printf("  %s\n", entry->filename);
        }
    }
}
