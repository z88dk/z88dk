//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "const_symbols.h"
#include "errors.h"
#include "options.h"
#include "preproc.h"
#include "uthash.h"
#include "utils.h"
#include "utlist.h"
#include "utstring.h"
#include <stdio.h>

//-----------------------------------------------------------------------------
// Preprocessor define
//-----------------------------------------------------------------------------
Define* define_new(const char* name, const char* filename, int line_num) {
    Define* define = xnew(Define);
    define->name = spool_add(name);
    define->filename = spool_add(filename);
    define->line_num = line_num;
    return define;
}

void define_add_arg(Define* define, const char* arg_name) {
    if (define->num_args >= MAX_MACRO_ARGS) {
        error_at_filename(define->filename, define->line_num,
                          "Too many macro arguments, max %d", MAX_MACRO_ARGS);
        return;
    }
    for (int i = 0; i < define->num_args; i++) {
        if (strcmp(define->args[i], arg_name) == 0) {
            error_at_filename(define->filename, define->line_num,
                              "Duplicate macro argument '%s'", arg_name);
            return;
        }
    }

    define->args[define->num_args++] = spool_add(arg_name);
}

void define_free(Define* define) {
    tokens_free_all(&define->tokens);
    xfree(define);
}

void defines_free_all(Define** head) {
    Define* define, * tmp;
    HASH_ITER(hh, *head, define, tmp) {
        HASH_DEL(*head, define);  // delete; head advances to next
        define_free(define);
    }
}

void defines_dump(Define** head, FILE* fp) {
    Define* define, * tmp;
    HASH_ITER(hh, *head, define, tmp) {
        fprintf(fp, "Define at %s:%d: %s",
                define->filename, define->line_num, define->name);
        if (define->num_args > 0) {
            fprintf(fp, "(");
            for (int i = 0; i < define->num_args; i++) {
                fprintf(fp, "%s", define->args[i]);
                if (i < define->num_args - 1) {
                    fprintf(fp, ", ");
                }
            }
            fprintf(fp, ")");
        }
        fprintf(fp, " = %s\n", tokens_to_string(define->tokens));
    }
}

//-----------------------------------------------------------------------------
// Preproc life time
//-----------------------------------------------------------------------------
Preproc* preproc_new(void) {
    Preproc* pp = xnew(Preproc);
    pp->input_depth = 0;

    // load symbols from options
    ConstSymbol* c_sym, *c_tmp;
    HASH_ITER(hh, g_options.defines, c_sym, c_tmp) {
        // create new symbol
        Define* p_sym = define_new(c_sym->name,
                                   c_sym->filename, c_sym->line_num);

        // scan numeric representation of value
        bool ok = scan_text(&p_sym->tokens,
                            format_number(c_sym->value),
                            c_sym->filename, c_sym->line_num);
        xassert(ok);

        // remove TK_EOL from the end of tokens
        tokens_remove_last_eol(&p_sym->tokens);

        // insert to pp->defines
        Define* s;
        HASH_FIND_STR(pp->defines, c_sym->name, s);
        xassert(s == NULL);     // symbol cannot exist
        HASH_ADD_STR(pp->defines, name, p_sym);
    }

    return pp;
}

void preproc_free(Preproc* pp) {
    while (pp->input_depth > 0) {
        preproc_pop(pp);
    }
    defines_free_all(&pp->defines);
    xfree(pp);
}

void preproc_pop(Preproc* pp) {
    if (pp->input_depth <= 0) {
        error("Preprocessor input stack underflow");
        return;
    }

    // free tokens
    InputEntry* entry = &pp->input_stack[--pp->input_depth];
    tokens_free_all(&entry->tokens);
}

// looks for a file in the parent directories of the current input files
// returns NULL if not found, or the full path in string pool if found
static const char* find_in_input_stack(Preproc* pp, const char* filename) {
    UT_string* path_buf;
    utstring_new(path_buf);

    for (int i = pp->input_depth - 1; i >= 0; i--) {
        InputEntry* entry = &pp->input_stack[i];
        if (entry->type == INPUT_FILE) {
            utstring_clear(path_buf);
            utstring_printf(path_buf, "%s/%s", entry->dir, filename);
            const char* full_path = utstring_body(path_buf);
            if (file_is_regular(full_path)) {
                const char* result = spool_add(full_path);
                utstring_free(path_buf);
                return result;
            }
        }
    }
    utstring_free(path_buf);
    return NULL;
}

// find file in include path
static const char* find_in_includes(const char* filename) {
    UT_string* path_buf;
    utstring_new(path_buf);
    FileEntry* entry = NULL;
    DL_FOREACH(g_options.includes, entry) {
        utstring_clear(path_buf);
        utstring_printf(path_buf, "%s/%s", entry->filename, filename);
        const char* full_path = utstring_body(path_buf);
        if (file_is_regular(full_path)) {
            const char* result = spool_add(full_path);
            utstring_free(path_buf);
            return result;
        }
    }
    utstring_free(path_buf);
    return NULL;
}

// find file in include path and input stack directories
static const char* find_source_file(Preproc* pp, const char* filename,
                                    const char* parent_filename,
                                    int parent_line_num) {
    // if file exists, return it
    if (file_is_regular(filename)) {
        return spool_add(filename);
    }

    // search in -I path
    const char* found_filename = find_in_includes(filename);
    if (found_filename != NULL) {
        return found_filename;
    }

    // search in the directories of the parent files
    found_filename = find_in_input_stack(pp, filename);
    if (found_filename != NULL) {
        return found_filename;
    }

    // error
    error_at_filename(parent_filename, parent_line_num,
                      "Cannot open source file '%s'", filename);
    return NULL;
}

bool preproc_push_file(Preproc* pp, const char* filename,
                       const char* parent_filename, int parent_line_num) {
    // check limit
    if (pp->input_depth >= MAX_PREPROC_DEPTH) {
        error("Preprocessor input stack overflow, max depth %d",
              MAX_PREPROC_DEPTH);
        return false;
    }

    // search file current dir, -I path and parent dirs
    const char* found_filename = find_source_file(pp, filename,
                                 parent_filename, parent_line_num);
    if (!found_filename) {
        // error already reported
        return false;
    }

    // read file
    SourceLine* lines = NULL;
    if (!read_source_file(&lines, found_filename)) {
        // error already reported
        source_lines_free_all(&lines);
        return false;
    }

    // scan text
    Token* tokens = NULL;
    if (!scan_source(&tokens, lines)) {
        // error already reported
        source_lines_free_all(&lines);
        tokens_free_all(&tokens);
        return false;
    }

    // add new entry
    InputEntry* entry = &pp->input_stack[pp->input_depth++];
    entry->type = INPUT_FILE;
    entry->tokens = tokens;
    entry->cur_token = tokens;
    entry->filename = spool_add(filename);
    entry->dir = spool_add(file_dirname(filename));
    entry->macro_name = NULL;

    return true;
}

bool preproc_push_macro(Preproc* pp, const char* macro_name,
                        const Token* tokens) {
    // check limit
    if (pp->input_depth >= MAX_PREPROC_DEPTH) {
        error("Preprocessor input stack overflow, max depth %d",
              MAX_PREPROC_DEPTH);
        return false;
    }

    // add new entry
    InputEntry* entry = &pp->input_stack[pp->input_depth++];
    entry->type = INPUT_MACRO;
    entry->tokens = tokens_clone_all(tokens);
    entry->cur_token = entry->tokens;
    entry->filename = NULL;
    entry->dir = NULL;
    entry->macro_name = spool_add(macro_name);

    return true;
}

//-----------------------------------------------------------------------------
// Preproc token scanning
//-----------------------------------------------------------------------------
static InputEntry* cur_entry(Preproc* pp) {
    if (pp->input_depth <= 0) {
        return NULL;
    }
    return &pp->input_stack[pp->input_depth - 1];
}

static const Token* peek_token(Preproc* pp) {
    InputEntry* entry = cur_entry(pp);
    if (entry == NULL) {
        return NULL;
    }
    return entry->cur_token;
}

static const Token* next_token(Preproc* pp) {
    InputEntry* entry = cur_entry(pp);
    if (entry == NULL) {
        return NULL;
    }
    Token* next_token = entry->cur_token->next;
    if (next_token != NULL) {
        entry->cur_token = next_token;
        return next_token;
    }

    // pop a level and return cur_token of the new top level
    while (true) {
        preproc_pop(pp);
        entry = cur_entry(pp);
        if (entry == NULL) {
            break;
        }
        if (entry->cur_token != NULL) {
            return entry->cur_token;
        }
    }
    return NULL; // end of input
}

//-----------------------------------------------------------------------------
// Preproc line scanning and macro expansion
//-----------------------------------------------------------------------------
static bool collect_line(Preproc* pp, Token** line_tokens) {
    *line_tokens = NULL;

    // collect tokens until EOL or EOF
    while (true) {
        // get current token, exit loop if NULL
        const Token* token = peek_token(pp);
        if (token == NULL) {
            break;
        }

        // TODO: expand macros

        // copy token to line_tokens, exit loop if EOL
        Token* new_token = token_clone(token);
        DL_APPEND(*line_tokens, new_token);
        next_token(pp);
        if (new_token->type == TK_EOL) {
            break;
        }
    }

    return *line_tokens != NULL;
}

//-----------------------------------------------------------------------------
// Preproc directives processing
//-----------------------------------------------------------------------------
static bool process_include(Preproc* pp, Token* tokens) {
    Token* p = tokens;

    // find #INCLUDE or INCLUDE
    Token* filename_tok = NULL;
    if (p && p->keyword == KW_INCLUDE) {
        filename_tok = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next && p->next->keyword == KW_INCLUDE) {
        filename_tok = p->next->next;
    }
    else {
        return false;   // not INCLUDE
    }

    // check arguments
    if (!filename_tok || filename_tok->type != TK_STR) {
        error_at_token(tokens, "Expected filename after INCLUDE");
        return true;    // found INCLUDE but error
    }
    const char* filename = filename_tok->value.str_value;

    if (filename_tok->next && filename_tok->next->type != TK_EOL) {
        error_at_token(tokens, "Extra text after INCLUDE '%s'",
                       filename_tok->next->text);
        return true;    // found INCLUDE but error
    }

    // check for recursive includes
    for (int i = pp->input_depth - 1; i >= 0; i--) {
        InputEntry* entry = &pp->input_stack[i];
        if (entry->type == INPUT_FILE &&
                strcmp(entry->filename, filename) == 0) {
            error_at_token(tokens, "Recursive include file '%s'",
                           filename);
            return true;    // found INCLUDE but error
        }
    }

    // push input file
    if (!preproc_push_file(pp, filename,
                           filename_tok->filename, filename_tok->line_num)) {
        // error already reported
        return true;    // found INCLUDE but error
    }

    return true;
}

static bool process_define(Preproc* pp, Token* tokens) {
    Token* p = tokens;

    // find #DEFINE or DEFINE
    if (p && p->keyword == KW_DEFINE) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next && p->next->keyword == KW_DEFINE) {
        p = p->next->next;
    }
    else {
        return false;   // not DEFINE
    }

    // must have a name
    if (!p || p->type != TK_IDENT) {
        error_at_token(tokens, "Expected identifier after DEFINE");
        return true;    // found DEFINE but error
    }
    const char* name = p->value.str_value;
    Define* define = define_new(name, p->filename, p->line_num);

    // check if there's a '(' immediately after the name for macro arguments
    if (p->next && p->next->type == TK_LEFT_PAREN &&
            p->column + p->length == p->next->column) {
        p = p->next->next;
        while (p && p->type != TK_RIGHT_PAREN) {
            if (p->type != TK_IDENT) {
                error_at_token(tokens,
                               "Expected identifier in macro argument list");
                define_free(define);
                return true;    // found DEFINE but error
            }
            define_add_arg(define, p->value.str_value);
            p = p->next;
            if (p && p->type == TK_COMMA) {
                p = p->next; // skip comma
            }
        }
        if (!p || p->type != TK_RIGHT_PAREN) {
            error_at_token(tokens,
                           "Expected ')' to close macro argument list");
            define_free(define);
            return true;    // found DEFINE but error
        }
    }

    // move past the closing parenthesis or the name if no arguments
    p = p->next;

    // skip an optional '=' sign
    if (p && p->type == TK_EQUAL) {
        p = p->next;
    }

    // collect the rest of the tokens as the replacement list
    while (p && p->type != TK_EOL) {
        Token* new_token = token_clone(p);
        DL_APPEND(define->tokens, new_token);
        p = p->next;
    }

    // insert to pp->defines
    Define* existing;
    HASH_FIND_STR(pp->defines, name, existing);
    if (existing) {
        error_at_token(tokens, "Redefinition of symbol '%s'", name);
        define_free(define);
        return true;    // found DEFINE but error
    }
    HASH_ADD_STR(pp->defines, name, define);

    return true;
}

bool preproc_next_line(Preproc* pp, Token** line_tokens) {
    while (true) {
        if (!collect_line(pp, line_tokens)) {
            return false;
        }

        if (process_include(pp, *line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_define(pp, *line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        /*
        if (process_equ(pp, *line_tokens)) {
            // EQU is interpreted to generate a variable and
            // returned to the assember for further processing
            return true;
        }

        if (process_undef(pp, *line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }
        */

        return true;
    }
}

//-----------------------------------------------------------------------------
// Preproc dump
//-----------------------------------------------------------------------------
void preproc_dump(const char* filename, FILE* fp) {
    // open and start preprocessing of the source file
    Preproc* pp = preproc_new();
    if (!preproc_push_file(pp, filename, "<command-line>", 0)) {
        // error already reported
        preproc_free(pp);
        return;
    }

    // read line by line
    Token* line_tokens = NULL;
    while (preproc_next_line(pp, &line_tokens)) {
        xassert(line_tokens != NULL);
        fprintf(fp, "%s:%d: %s",
                line_tokens->filename, line_tokens->line_num,
                tokens_to_string(line_tokens));
        tokens_free_all(&line_tokens);
    }

    // dump symbols
    defines_dump(&pp->defines, fp);

    preproc_free(pp);
}
