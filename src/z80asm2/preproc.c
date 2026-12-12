//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "const_symbols.h"
#include "errors.h"
#include "expr.h"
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
    define->probing = false;
    return define;
}

bool define_add_arg(Define* define, const char* arg_name) {
    if (define->num_args >= MAX_MACRO_ARGS) {
        error_at_filename(define->filename, define->line_num,
                          "Too many macro arguments, max %d", MAX_MACRO_ARGS);
        return false;
    }
    for (int i = 0; i < define->num_args; i++) {
        if (strcmp(define->args[i], arg_name) == 0) {
            error_at_filename(define->filename, define->line_num,
                              "Duplicate macro argument '%s'", arg_name);
            return false;
        }
    }

    define->args[define->num_args++] = spool_add(arg_name);
    return true;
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
// Preprocessor macro
//-----------------------------------------------------------------------------
Macro* macro_new(const char* name, const char* filename, int line_num) {
    Macro* macro = xnew(Macro);
    macro->name = spool_add(name);
    macro->filename = spool_add(filename);
    macro->line_num = line_num;
    macro->probing = false;
    return macro;
}

bool macro_add_arg(Macro* macro, const char* arg_name) {
    if (macro->num_args >= MAX_MACRO_ARGS) {
        error_at_filename(macro->filename, macro->line_num,
                          "Too many macro arguments, max %d", MAX_MACRO_ARGS);
        return false;
    }
    for (int i = 0; i < macro->num_args; i++) {
        if (strcmp(macro->args[i], arg_name) == 0) {
            error_at_filename(macro->filename, macro->line_num,
                              "Duplicate macro argument '%s'", arg_name);
            return false;
        }
    }

    macro->args[macro->num_args++] = spool_add(arg_name);
    return true;
}

void macro_free(Macro* macro) {
    tokens_free_all(&macro->tokens);
    xfree(macro);
}

void macros_free_all(Macro** head) {
    Macro* macro, * tmp;
    HASH_ITER(hh, *head, macro, tmp) {
        HASH_DEL(*head, macro);  // delete; head advances to next
        macro_free(macro);
    }
}

void macros_dump(Macro** head, FILE* fp) {
    Macro* macro, * tmp;
    HASH_ITER(hh, *head, macro, tmp) {
        fprintf(fp, "Macro at %s:%d: %s",
                macro->filename, macro->line_num, macro->name);
        if (macro->num_args > 0) {
            fprintf(fp, "(");
            for (int i = 0; i < macro->num_args; i++) {
                fprintf(fp, "%s", macro->args[i]);
                if (i < macro->num_args - 1) {
                    fprintf(fp, ", ");
                }
            }
            fprintf(fp, ")");
        }
        fprintf(fp, ":\n%s\nENDM\n", tokens_to_string(macro->tokens));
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
    macros_free_all(&pp->macros);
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

// Takes ownership of define, including when redefinition is rejected.
bool preproc_define_add(Define** defines, Define* define) {
    Define* existing;
    HASH_FIND_STR(*defines, define->name, existing);
    if (existing) {
        error_at_filename(define->filename, define->line_num,
                          "Redefinition of symbol '%s'", define->name);
        define_free(define);
        return false;
    }

    HASH_ADD_STR(*defines, name, define);
    return true;
}

Define* preproc_define_lookup(Define** defines, const char* name) {
    Define* define = NULL;
    HASH_FIND_STR(*defines, name, define);
    return define;
}

bool preproc_macro_add(Macro** macros, Macro* macro) {
    Macro* existing;
    HASH_FIND_STR(*macros, macro->name, existing);
    if (existing) {
        error_at_filename(macro->filename, macro->line_num,
                          "Redefinition of macro '%s'", macro->name);
        macro_free(macro);
        return false;
    }

    HASH_ADD_STR(*macros, name, macro);
    return true;
}

Macro* preproc_macro_lookup(Macro** macros, const char* name) {
    Macro* macro = NULL;
    HASH_FIND_STR(*macros, name, macro);
    return macro;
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
    entry->macro = NULL;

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
    entry->macro = NULL;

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
    while (true) {
        InputEntry* entry = cur_entry(pp);
        if (entry == NULL) {
            return NULL;
        }
        if (entry->cur_token != NULL) {
            return entry->cur_token;
        }
        preproc_pop(pp);
    }
}

// Keep exhausted macro entries until their nested expansions finish.
static const Token* peek_unpopped_token(Preproc* pp) {
    for (int i = pp->input_depth - 1; i >= 0; i--) {
        if (pp->input_stack[i].cur_token != NULL) {
            return pp->input_stack[i].cur_token;
        }
    }
    return NULL;
}

static void next_token(Preproc* pp) {
    for (int i = pp->input_depth - 1; i >= 0; i--) {
        InputEntry* entry = &pp->input_stack[i];
        if (entry->cur_token != NULL) {
            entry->cur_token = entry->cur_token->next;
            return;
        }
    }
}

//-----------------------------------------------------------------------------
// Preproc line scanning and macro expansion
//-----------------------------------------------------------------------------
static bool collect_macro_args(Preproc* pp, Token** args, int* num_args,
                               const char* filename, int line_num
                              ) {
    *num_args = 0;
    Token* arg_tokens = NULL;

    const Token* token = peek_unpopped_token(pp);
    if (token == NULL || token->type != TK_LEFT_PAREN) {
        error_at_filename(filename, line_num, "Expected '(' after macro name");
        return false;
    }
    next_token(pp); // skip '('

    int paren_depth = 1;
    while (true) {
        token = peek_unpopped_token(pp);
        if (token == NULL || token->type == TK_EOL) {
            break;
        }
        if (token->type == TK_LEFT_PAREN) {
            paren_depth++;
        }
        else if (token->type == TK_RIGHT_PAREN) {
            if (--paren_depth == 0) {
                // end of argument list
                next_token(pp); // consume ')'
                break;
            }
        }
        else if (token->type == TK_COMMA && paren_depth == 1) {
            if (*num_args >= MAX_MACRO_ARGS) {
                error_at_filename(filename, line_num,
                                  "Too many macro arguments, max %d", MAX_MACRO_ARGS);
                goto fail;
            }
            // end of current argument
            Token* arg_copy = tokens_clone_all(arg_tokens);
            args[(*num_args)++] = arg_copy;
            tokens_free_all(&arg_tokens);
            next_token(pp); // consume ','
            continue;
        }

        // copy token to current argument
        Token* new_token = token_clone(token);
        DL_APPEND(arg_tokens, new_token);
        next_token(pp);
    }

    // check parens balance
    if (paren_depth != 0) {
        error_at_filename(filename, line_num,
                          "Unmatched '(' in macro arguments");
        goto fail;
    }

    if (*num_args >= MAX_MACRO_ARGS) {
        error_at_filename(filename, line_num,
                          "Too many macro arguments, max %d", MAX_MACRO_ARGS);
        goto fail;
    }

    args[(*num_args)++] = arg_tokens;
    return true;

fail:
    tokens_free_all(&arg_tokens);
    for (int i = 0; i < *num_args; i++) {
        tokens_free_all(&args[i]);
    }
    *num_args = 0;
    return false;
}

typedef struct MacroArg {
    const char* name;
    Token* tokens;
    UT_hash_handle hh;
} MacroArg;

static Token* expand_macro(Preproc* pp, const Define* define,
                           const char* filename, int line_num
                          ) {
    Token* args[MAX_MACRO_ARGS] = { 0 };
    int num_args = 0;

    // collect macro arguments if any
    if (define->num_args > 0) {
        if (!collect_macro_args(pp, args, &num_args, filename, line_num)) {
            // error already reported
            return NULL;
        }
        if (num_args != define->num_args) {
            error_at_filename(filename, line_num,
                              "Macro '%s' expects %d arguments, got %d",
                              define->name, define->num_args, num_args);
            for (int i = 0; i < num_args; i++) {
                tokens_free_all(&args[i]);
            }
            return NULL;
        }
    }

    // make a hash table of macro arguments for easy lookup
    MacroArg* arg_table = NULL;
    for (int i = 0; i < define->num_args; i++) {
        MacroArg* arg = xnew(MacroArg);
        arg->name = define->args[i];
        arg->tokens = args[i];
        HASH_ADD_STR(arg_table, name, arg);
    }

    // create the replacement list of tokens, replacing macro arguments
    // with their values
    Token* replacement_tokens = NULL;
    for (Token* t = define->tokens;
            t != NULL && t->type != TK_EOL;
            t = t->next
        ) {
        if (t->type == TK_HASH && t->next && t->next->type == TK_IDENT) {
            MacroArg* arg = NULL;
            HASH_FIND_STR(arg_table, t->next->value.str_value, arg);
            if (arg != NULL) {
                UT_string* text;
                utstring_new(text);
                const Token* previous = NULL;
                for (const Token* arg_t = arg->tokens; arg_t;
                        arg_t = arg_t->next) {
                    if (previous &&
                            arg_t->column > previous->column + previous->length) {
                        utstring_printf(text, " ");
                    }
                    utstring_printf(text, "%s", arg_t->text);
                    previous = arg_t;
                }
                Token* new_token = token_clone(t);
                new_token->type = TK_STRINGIZE;
                new_token->value.str_value = spool_add(utstring_body(text));
                utstring_free(text);
                DL_APPEND(replacement_tokens, new_token);
                t = t->next;
                continue;
            }
        }
        if (t->type == TK_IDENT) {
            MacroArg* arg = NULL;
            HASH_FIND_STR(arg_table, t->value.str_value, arg);
            if (arg != NULL) {
                // replace with argument tokens
                for (Token* arg_t = arg->tokens;
                        arg_t != NULL;
                        arg_t = arg_t->next
                    ) {
                    Token* new_token = token_clone(arg_t);
                    DL_APPEND(replacement_tokens, new_token);
                }
                continue;
            }
        }

        // copy token as is
        Token* new_token = token_clone(t);
        DL_APPEND(replacement_tokens, new_token);
    }

    // delete the argument hash table
    MacroArg* arg, * tmp;
    HASH_ITER(hh, arg_table, arg, tmp) {
        HASH_DEL(arg_table, arg);
        tokens_free_all(&arg->tokens);
        xfree(arg);
    }

    return replacement_tokens;
}

static bool is_define(const Token* tokens) {
    const Token* p = tokens;

    // find #DEFINE or DEFINE
    if (p && (p->keyword == KW_DEFINE ||
              p->keyword == KW_UNDEF ||
              p->keyword == KW_UNDEFINE)
       ) {
        return true;
    }

    if (p && p->type == TK_HASH &&
            p->next &&
            (p->next->keyword == KW_DEFINE ||
             p->next->keyword == KW_UNDEF ||
             p->next->keyword == KW_UNDEFINE)
       ) {
        return true;
    }

    return false;
}

static bool is_ifdef(const Token* tokens) {
    const Token* p = tokens;

    // find #IFDEF or IFDEF
    if (p &&
            (p->keyword == KW_IFDEF ||
             p->keyword == KW_IFNDEF ||
             p->keyword == KW_ELIFDEF ||
             p->keyword == KW_ELIFNDEF ||
             p->keyword == KW_ELSEIFDEF ||
             p->keyword == KW_ELSEIFNDEF)) {
        return true;
    }

    if (p && p->type == TK_HASH &&
            p->next &&
            (p->next->keyword == KW_IFDEF ||
             p->next->keyword == KW_IFNDEF ||
             p->next->keyword == KW_ELIFDEF ||
             p->next->keyword == KW_ELIFNDEF ||
             p->next->keyword == KW_ELSEIFDEF ||
             p->next->keyword == KW_ELSEIFNDEF)) {
        return true;
    }

    return false;
}

static bool macro_in_stack(Preproc* pp, const char* macro_name) {
    for (int i = 0; i < pp->input_depth; i++) {
        InputEntry* entry = &pp->input_stack[i];
        if (entry->type == INPUT_MACRO &&
                strcmp(entry->macro_name, macro_name) == 0) {
            return true;
        }
    }
    return false;
}

static bool collect_line_unexpanded(Preproc* pp, Token** line_tokens) {
    // initialize return value
    *line_tokens = NULL;

    // collect tokens until EOL or EOF
    while (true) {
        // get current token, exit loop if NULL
        const Token* token = peek_token(pp);
        if (token == NULL) {
            break;
        }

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

static bool collect_line(Preproc* pp, Token** line_tokens) {
    // initialize return value
    *line_tokens = NULL;

    // collect tokens until EOL or EOF
    while (true) {
        // get current token, exit loop if NULL
        const Token* token = peek_token(pp);
        if (token == NULL) {
            break;
        }

        // expand macros if defined and not already in the stack
        const Define* define = NULL;
        const char* name = NULL;
        if (token->type == TK_IDENT &&
                (name = token->value.str_value) != NULL &&
                (define = preproc_define_lookup(&pp->defines, name)) != NULL &&
                !macro_in_stack(pp, name) &&
                !is_define(*line_tokens) &&
                !is_ifdef(*line_tokens)
           ) {
            const char* filename = token->filename;
            int line_num = token->line_num;
            next_token(pp);

            Token* replacement_tokens = expand_macro(pp, define,
                                        filename, line_num);
            if (replacement_tokens != NULL) {
                preproc_push_macro(pp, name, replacement_tokens);
                tokens_free_all(&replacement_tokens);
            }
            continue;
        }

        if (token->type == TK_STRINGIZE) {
            Token* new_token = token_clone(token);
            new_token->type = TK_STR;
            new_token->text = format_c_string(new_token->value.str_value);
            new_token->length = (int)strlen(new_token->text);
            DL_APPEND(*line_tokens, new_token);
            next_token(pp);
            continue;
        }

        // expand token pasting operator '##' if in macro expansion
        if (token->type == TK_DOUBLE_HASH &&
                cur_entry(pp)->type == INPUT_MACRO) {
            Token* left_token = *line_tokens ? (*line_tokens)->prev : NULL;
            const char* filename = token->filename;
            int line_num = token->line_num;
            next_token(pp);

            const Token* right_token = peek_token(pp);
            if (left_token == NULL || left_token->type == TK_EOL ||
                    right_token == NULL || right_token->type == TK_EOL) {
                error_at_filename(filename, line_num,
                                  "Expected tokens on both sides of '##'");
                continue;
            }

            UT_string* paste_text;
            utstring_new(paste_text);
            utstring_printf(paste_text, "%s%s", left_token->text,
                            right_token->text);

            Token* pasted_tokens = NULL;
            bool paste_ok = scan_text(&pasted_tokens,
                                      utstring_body(paste_text),
                                      filename, line_num);
            tokens_remove_last_eol(&pasted_tokens);
            if (!paste_ok || pasted_tokens == NULL ||
                    pasted_tokens->next != NULL) {
                if (paste_ok) {
                    error_at_filename(filename, line_num,
                                      "Token paste does not form one token");
                }
                tokens_free_all(&pasted_tokens);
            }
            else {
                left_token->type = pasted_tokens->type;
                left_token->keyword = pasted_tokens->keyword;
                left_token->text = pasted_tokens->text;
                left_token->length = pasted_tokens->length;
                left_token->value = pasted_tokens->value;
                tokens_free_all(&pasted_tokens);
            }
            utstring_free(paste_text);
            next_token(pp);
            continue;
        }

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
static bool process_include(Preproc* pp, Token** head) {
    Token* p = *head;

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
        error_at_token(*head, "Expected filename after INCLUDE");
        return true;    // found INCLUDE but error
    }
    const char* filename = filename_tok->value.str_value;

    if (filename_tok->next && filename_tok->next->type != TK_EOL) {
        error_at_token(*head, "Extra text after INCLUDE '%s'",
                       filename_tok->next->text);
        return true;    // found INCLUDE but error
    }

    // check for recursive includes
    for (int i = pp->input_depth - 1; i >= 0; i--) {
        InputEntry* entry = &pp->input_stack[i];
        if (entry->type == INPUT_FILE &&
                strcmp(entry->filename, filename) == 0) {
            error_at_token(*head, "Recursive include file '%s'",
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

static bool process_define(Preproc* pp, Token** head, bool* modified_line) {
    Token* p = *head;
    const char* filename = p ? p->filename : NULL;
    int line_num = p ? p->line_num : 0;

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
        error_at_token(*head, "Expected identifier after DEFINE");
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
                error_at_token(*head,
                               "Expected identifier in macro argument list");
                define_free(define);
                return true;    // found DEFINE but error
            }
            if (!define_add_arg(define, p->value.str_value)) {
                // error already reported
                define_free(define);
                return true;    // found DEFINE but error
            }
            p = p->next;
            if (p && p->type == TK_COMMA) {
                p = p->next; // skip comma
            }
        }
        if (!p || p->type != TK_RIGHT_PAREN) {
            error_at_token(*head,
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

    // if replacement list is empty, define as a constant with value 1
    if (define->tokens == NULL) {
        Token* one_token = xnew(Token);
        one_token->type = TK_INT;
        one_token->text = spool_add("1");
        one_token->value.int_value = 1;
        one_token->filename = filename;
        one_token->line_num = line_num;
        DL_APPEND(define->tokens, one_token);
    }

    // insert to pp->defines
    if (!preproc_define_add(&pp->defines, define)) {
        // error already reported
        return true;    // found DEFINE but error
    }

    // if replacement list is a constant expression, evaluate it and store
    // the result as a constant
    int value = 0;
    if (expr_define_is_const(name, pp->defines, &value)) {
        tokens_free_all(&define->tokens);
        Token* value_token = xnew(Token);
        value_token->type = TK_INT;
        value_token->text = format_number(value);
        value_token->value.int_value = value;
        value_token->filename = filename;
        value_token->line_num = line_num;
        DL_APPEND(define->tokens, value_token);

        // create DEFC instruction to define the constant in the output
        *modified_line = true;
        tokens_free_all(head);
        Token* defc_token = xnew(Token);
        defc_token->type = TK_IDENT;
        defc_token->keyword = KW_DEFC;
        defc_token->text = spool_add("DEFC");
        defc_token->value.str_value = defc_token->text;
        defc_token->filename = filename;
        defc_token->line_num = line_num;
        DL_APPEND(*head, defc_token);

        Token* name_token = xnew(Token);
        name_token->type = TK_IDENT;
        name_token->text = spool_add(name);
        name_token->value.str_value = name_token->text;
        name_token->filename = filename;
        name_token->line_num = line_num;
        DL_APPEND(*head, name_token);

        Token* equal_token = xnew(Token);
        equal_token->type = TK_EQUAL;
        equal_token->text = spool_add("=");
        equal_token->filename = filename;
        equal_token->line_num = line_num;
        DL_APPEND(*head, equal_token);

        Token* value_token2 = xnew(Token);
        value_token2->type = TK_INT;
        value_token2->text = format_number(value);
        value_token2->value.int_value = value;
        value_token2->filename = filename;
        value_token2->line_num = line_num;
        DL_APPEND(*head, value_token2);

        Token* eol_token = xnew(Token);
        eol_token->type = TK_EOL;
        eol_token->text = spool_add("\n");
        eol_token->filename = filename;
        eol_token->line_num = line_num;
        DL_APPEND(*head, eol_token);

        return false; // found DEFINE and modified line to DEFC
    }

    return true;
}

static bool process_undef(Preproc* pp, Token** head, bool* modified_line) {
    Token* p = *head;
    const char* filename = p ? p->filename : NULL;
    int line_num = p ? p->line_num : 0;

    // find #UNDEF or UNDEF
    if (p && (p->keyword == KW_UNDEF || p->keyword == KW_UNDEFINE)) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next &&
             (p->next->keyword == KW_UNDEF || p->next->keyword == KW_UNDEFINE)) {
        p = p->next->next;
    }
    else {
        return false;   // not UNDEF
    }

    // must have a name
    if (!p || p->type != TK_IDENT) {
        error_at_token(*head, "Expected identifier after UNDEF");
        return true;    // found UNDEF but error
    }
    const char* name = p->value.str_value;
    p = p->next;

    // check if there is extra text after UNDEF
    if (p && p->type != TK_EOL) {
        error_at_token(*head, "Extra text after UNDEF '%s'", p->text);
        return true;    // found UNDEF but error
    }

    // remove from pp->defines
    Define* define = NULL;
    HASH_FIND_STR(pp->defines, name, define);
    if (define) {
        HASH_DEL(pp->defines, define);
        define_free(define);
    }

    // create an UNDEF instruction to the assembler
    tokens_free_all(head);
    Token* undef_token = xnew(Token);
    undef_token->type = TK_IDENT;
    undef_token->keyword = KW_UNDEF;
    undef_token->text = spool_add("UNDEF");
    undef_token->value.str_value = undef_token->text;
    undef_token->filename = filename;
    undef_token->line_num = line_num;
    DL_APPEND(*head, undef_token);

    Token* name_token = xnew(Token);
    name_token->type = TK_IDENT;
    name_token->text = spool_add(name);
    name_token->value.str_value = name_token->text;
    name_token->filename = filename;
    name_token->line_num = line_num;
    DL_APPEND(*head, name_token);

    Token* eol_token = xnew(Token);
    eol_token->type = TK_EOL;
    eol_token->text = spool_add("\n");
    eol_token->filename = filename;
    eol_token->line_num = line_num;
    DL_APPEND(*head, eol_token);

    *modified_line = true;

    return true; // found UNDEF and removed symbol if it existed
}

static bool process_equ(Preproc* pp, Token** head) {
    Token* p = *head;

    // first token must be an identifier
    if (!p || p->type != TK_IDENT) {
        return false;   // not EQU
    }
    Token* name_token = p;
    p = p->next;

    // there can be an optional ':'
    if (p && p->type == TK_COLON) {
        p = p->next;
    }

    // next must be '=' or 'EQU'
    if (!p || (p->type != TK_EQUAL && p->keyword != KW_EQU)) {
        return false;   // not EQU
    }
    p = p->next;

    // check if expression evaluates to a constant
    int value = 0;
    if (!expr_tokens_is_const(p, pp->defines, &value)) {
        return true;   // EQU passed to assembler for further processing
    }

    // define the constant
    Define* define = define_new(name_token->value.str_value,
                                name_token->filename, name_token->line_num);

    Token* value_token = xnew(Token);
    value_token->type = TK_INT;
    value_token->text = format_number(value);
    value_token->value.int_value = value;
    value_token->filename = name_token->filename;
    value_token->line_num = name_token->line_num;
    DL_APPEND(define->tokens, value_token);

    // add to pp->defines, check for redefinition
    if (!preproc_define_add(&pp->defines, define)) {
        // error already reported
        return true;    // found EQU but error
    }

    return true; // found EQU and defined constant
}

static bool process_defc(Preproc* pp, Token** head) {
    Token* p = *head;

    // first token must be DEFC
    if (!p || p->keyword != KW_DEFC) {
        return false;   // not DEFC
    }
    p = p->next;

    // next there must be an identifier
    if (!p || p->type != TK_IDENT) {
        return false;   // not DEFC
    }
    Token* name_token = p;
    p = p->next;

    // next there must be a '='
    if (!p || p->type != TK_EQUAL) {
        return false;   // not DEFC
    }
    p = p->next;

    // check if expression evaluates to a constant
    int value = 0;
    if (!expr_tokens_is_const(p, pp->defines, &value)) {
        return true;   // DEFC passed to assembler for further processing
    }

    // define the constant
    Define* define = define_new(name_token->value.str_value,
                                name_token->filename, name_token->line_num);

    Token* value_token = xnew(Token);
    value_token->type = TK_INT;
    value_token->text = format_number(value);
    value_token->value.int_value = value;
    value_token->filename = name_token->filename;
    value_token->line_num = name_token->line_num;
    DL_APPEND(define->tokens, value_token);

    // add to pp->defines, check for redefinition
    if (!preproc_define_add(&pp->defines, define)) {
        // error already reported
        return true;    // found DEFC but error
    }

    return true; // found DEFC and defined constant
}

static bool process_if(Preproc* pp, Token** head) {
    Token* p = *head;

    // find #IF or IF
    if (p && p->keyword == KW_IF) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next && p->next->keyword == KW_IF) {
        p = p->next->next;
    }
    else {
        return false;   // not IF
    }

    // check if there is an expression after IF
    if (!p || p->type == TK_EOL) {
        error_at_token(*head, "Missing expression after IF");
        return true;    // found IF but error
    }

    // check if expression evaluates to a constant
    int value = 0;
    if (!expr_tokens_if_expr(p, pp->defines, &value)) {
        // error already reported
        return true;    // found IF but error
    }

    // push new IF frame
    if (pp->if_depth >= MAX_IF_DEPTH) {
        error_at_token(*head, "Too many nested IF blocks, max %d",
                       MAX_IF_DEPTH);
        return true;    // found IF but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_depth];
    frame->filename = (*head)->filename;
    frame->line_num = (*head)->line_num;
    frame->parent_active =
        (pp->if_depth == 0) || pp->if_stack[pp->if_depth - 1].emitting;
    frame->emitting = frame->parent_active && (value != 0);
    frame->branch_taken = frame->emitting;
    frame->seen_else = false;
    pp->if_depth++;

    return true; // found IF and processed it
}

static bool process_ifdef(Preproc* pp, Token** head) {
    Token* p = *head;

    // find #IFDEF or IFDEF
    if (p && p->keyword == KW_IFDEF) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next && p->next->keyword == KW_IFDEF) {
        p = p->next->next;
    }
    else {
        return false;   // not IFDEF
    }

    // check if there is an identifier after IFDEF
    if (!p || p->type != TK_IDENT) {
        error_at_token(*head, "Missing identifier after IFDEF");
        return true;    // found IFDEF but error
    }
    const char* name = p->value.str_value;
    p = p->next;

    // check if there is extra text after the identifier
    if (p && p->type != TK_EOL) {
        error_at_token(*head, "Extra text after IFDEF '%s'", p->text);
        return true;    // found IFDEF but error
    }

    // push new IF frame
    if (pp->if_depth >= MAX_IF_DEPTH) {
        error_at_token(*head, "Too many nested IF blocks, max %d",
                       MAX_IF_DEPTH);
        return true;    // found IFDEF but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_depth];
    frame->filename = (*head)->filename;
    frame->line_num = (*head)->line_num;
    frame->parent_active =
        (pp->if_depth == 0) || pp->if_stack[pp->if_depth - 1].emitting;
    frame->emitting = frame->parent_active &&
                      (preproc_define_lookup(&pp->defines, name) != NULL);
    frame->branch_taken = frame->emitting;
    frame->seen_else = false;
    pp->if_depth++;

    return true; // found IFDEF and processed it
}

static bool process_ifndef(Preproc* pp, Token** head) {
    Token* p = *head;

    // find #IFNDEF or IFNDEF
    if (p && p->keyword == KW_IFNDEF) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next && p->next->keyword == KW_IFNDEF) {
        p = p->next->next;
    }
    else {
        return false;   // not IFNDEF
    }

    // check if there is an identifier after IFNDEF
    if (!p || p->type != TK_IDENT) {
        error_at_token(*head, "Missing identifier after IFNDEF");
        return true;    // found IFNDEF but error
    }
    const char* name = p->value.str_value;
    p = p->next;

    // check if there is extra text after the identifier
    if (p && p->type != TK_EOL) {
        error_at_token(*head, "Extra text after IFNDEF '%s'", p->text);
        return true;    // found IFNDEF but error
    }

    // push new IF frame
    if (pp->if_depth >= MAX_IF_DEPTH) {
        error_at_token(*head, "Too many nested IF blocks, max %d",
                       MAX_IF_DEPTH);
        return true;    // found IFNDEF but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_depth];
    frame->filename = (*head)->filename;
    frame->line_num = (*head)->line_num;
    frame->parent_active =
        (pp->if_depth == 0) || pp->if_stack[pp->if_depth - 1].emitting;
    frame->emitting = frame->parent_active &&
                      (preproc_define_lookup(&pp->defines, name) == NULL);
    frame->branch_taken = frame->emitting;
    frame->seen_else = false;
    pp->if_depth++;

    return true; // found IFNDEF and processed it
}

static bool process_elseif(Preproc* pp, Token** head) {
    Token* p = *head;

    // find #ELSEIF or ELSEIF
    if (p && (p->keyword == KW_ELSEIF || p->keyword == KW_ELIF)) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next &&
             (p->next->keyword == KW_ELSEIF || p->next->keyword == KW_ELIF)
            ) {
        p = p->next->next;
    }
    else {
        return false;   // not ELSEIF
    }

    // check if there is an expression after ELSEIF
    if (!p || p->type == TK_EOL) {
        error_at_token(*head, "Missing expression after ELSEIF");
        return true;    // found ELSEIF but error
    }

    // check if we are inside an IF block
    if (pp->if_depth <= 0) {
        error_at_token(*head, "ELSEIF without matching IF");
        return true;    // found ELSEIF but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_depth - 1];
    if (frame->seen_else) {
        error_at_token(*head, "ELSEIF after ELSE");
        return true;    // found ELSEIF but error
    }

    // check if expression evaluates to a constant
    int value = 0;
    if (!expr_tokens_if_expr(p, pp->defines, &value)) {
        // error already reported
        return true;    // found ELSEIF but error
    }

    // update emitting state based on parent and branch taken
    frame->emitting = frame->parent_active && !frame->branch_taken && (value != 0);
    frame->branch_taken |= frame->emitting;

    return true; // found ELSEIF and processed it
}

static bool process_elseifdef(Preproc* pp, Token** head) {
    Token* p = *head;

    // find #ELSEIFDEF or ELSEIFDEF
    if (p && (p->keyword == KW_ELSEIFDEF || p->keyword == KW_ELIFDEF)) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next &&
             (p->next->keyword == KW_ELSEIFDEF || p->next->keyword == KW_ELIFDEF)) {
        p = p->next->next;
    }
    else {
        return false;   // not ELSEIFDEF
    }

    // check if there is an identifier after ELSEIFDEF
    if (!p || p->type != TK_IDENT) {
        error_at_token(*head, "Missing identifier after ELSEIFDEF");
        return true;    // found ELSEIFDEF but error
    }
    const char* name = p->value.str_value;
    p = p->next;

    // check if there is extra text after the identifier
    if (p && p->type != TK_EOL) {
        error_at_token(*head, "Extra text after ELSEIFDEF '%s'", p->text);
        return true;    // found ELSEIFDEF but error
    }

    // check if we are inside an IF block
    if (pp->if_depth <= 0) {
        error_at_token(*head, "ELSEIFDEF without matching IF");
        return true;    // found ELSEIFDEF but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_depth - 1];
    if (frame->seen_else) {
        error_at_token(*head, "ELSEIFDEF after ELSE");
        return true;    // found ELSEIFDEF but error
    }

    // update emitting state based on parent and branch taken
    frame->emitting = frame->parent_active &&
                      !frame->branch_taken &&
                      (preproc_define_lookup(&pp->defines, name) != NULL);
    frame->branch_taken |= frame->emitting;

    return true; // found ELSEIFDEF and processed it
}

static bool process_elseifndef(Preproc* pp, Token** head) {
    Token* p = *head;

    // find #ELSEIFNDEF or ELSEIFNDEF
    if (p && (p->keyword == KW_ELSEIFNDEF || p->keyword == KW_ELIFNDEF)) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next &&
             (p->next->keyword == KW_ELSEIFNDEF || p->next->keyword == KW_ELIFNDEF)) {
        p = p->next->next;
    }
    else {
        return false;   // not ELSEIFNDEF
    }

    // check if there is an identifier after ELSEIFNDEF
    if (!p || p->type != TK_IDENT) {
        error_at_token(*head, "Missing identifier after ELSEIFNDEF");
        return true;    // found ELSEIFNDEF but error
    }
    const char* name = p->value.str_value;
    p = p->next;

    // check if there is extra text after the identifier
    if (p && p->type != TK_EOL) {
        error_at_token(*head, "Extra text after ELSEIFNDEF '%s'", p->text);
        return true;    // found ELSEIFNDEF but error
    }

    // check if we are inside an IF block
    if (pp->if_depth <= 0) {
        error_at_token(*head, "ELSEIFNDEF without matching IF");
        return true;    // found ELSEIFNDEF but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_depth - 1];
    if (frame->seen_else) {
        error_at_token(*head, "ELSEIFNDEF after ELSE");
        return true;    // found ELSEIFNDEF but error
    }

    // update emitting state based on parent and branch taken
    frame->emitting = frame->parent_active &&
                      !frame->branch_taken &&
                      (preproc_define_lookup(&pp->defines, name) == NULL);
    frame->branch_taken |= frame->emitting;
    return true; // found ELSEIFNDEF and processed it
}

static bool process_else(Preproc* pp, Token** head) {
    Token* p = *head;

    // find #ELSE or ELSE
    if (p && p->keyword == KW_ELSE) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next && p->next->keyword == KW_ELSE) {
        p = p->next->next;
    }
    else {
        return false;   // not ELSE
    }

    // check if there is extra text after ELSE
    if (p && p->type != TK_EOL) {
        error_at_token(*head, "Extra text after ELSE '%s'", p->text);
        return true;    // found ELSE but error
    }

    // check if we are inside an IF block
    if (pp->if_depth <= 0) {
        error_at_token(*head, "ELSE without matching IF");
        return true;    // found ELSE but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_depth - 1];
    if (frame->seen_else) {
        error_at_token(*head, "Multiple ELSE in the same IF block");
        return true;    // found ELSE but error
    }

    frame->seen_else = true;
    frame->emitting = frame->parent_active && !frame->branch_taken;
    frame->branch_taken |= frame->emitting;

    return true; // found ELSE and processed it
}

static bool process_endif(Preproc* pp, Token** head) {
    Token* p = *head;
    // find #ENDIF or ENDIF
    if (p && p->keyword == KW_ENDIF) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next && p->next->keyword == KW_ENDIF) {
        p = p->next->next;
    }
    else {
        return false;   // not ENDIF
    }

    // check if there is extra text after ENDIF
    if (p && p->type != TK_EOL) {
        error_at_token(*head, "Extra text after ENDIF '%s'", p->text);
        return true;    // found ENDIF but error
    }

    // check if we are inside an IF block
    if (pp->if_depth <= 0) {
        error_at_token(*head, "ENDIF without matching IF");
        return true;    // found ENDIF but error
    }
    pp->if_depth--;

    return true; // found ENDIF and processed it
}

static bool parse_endm(Token** tokens) {
    Token* p = *tokens;

    // find #ENDM or ENDM
    if (p && p->keyword == KW_ENDM) {
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next && p->next->keyword == KW_ENDM) {
        p = p->next->next;
    }
    else {
        return false;   // not ENDM
    }

    // check if there is extra text after ENDM
    if (!p || p->type != TK_EOL) {
        error_at_token(*tokens, "Extra text after ENDM '%s'", p->text);
    }

    *tokens = p;
    return true;
}

static bool process_macro_definition(Preproc* pp, Token** head) {
    Token* p = *head;

    // find #MACRO or MACRO and collect name
    const char* name = NULL;
    if (p && p->type == TK_IDENT &&
            p->next && p->next->keyword == KW_MACRO) {
        name = p->value.str_value;
        p = p->next->next;
    }
    else if (p && p->keyword == KW_MACRO) {
        p = p->next;
        if (!p || p->type != TK_IDENT) {
            error_at_token(*head, "Expected identifier after MACRO");
            return true;    // found MACRO but error
        }
        name = p->value.str_value;
        p = p->next;
    }
    else if (p && p->type == TK_HASH &&
             p->next && p->next->keyword == KW_MACRO) {
        p = p->next->next;
        if (!p || p->type != TK_IDENT) {
            error_at_token(*head, "Expected identifier after MACRO");
            return true;    // found MACRO but error
        }
        name = p->value.str_value;
        p = p->next;
    }
    else {
        return false;   // not MACRO
    }

    // create a new macro
    Macro* macro = macro_new(name, (*head)->filename, (*head)->line_num);

    // check if there's a '('
    bool have_parens = false;
    if (p && p->type == TK_LEFT_PAREN) {
        have_parens = true;
        p = p->next;
    }

    // collect macro arguments
    while (p && p->type != TK_EOL) {
        if (have_parens && p->type == TK_RIGHT_PAREN) {
            p = p->next;
            have_parens = false;
            break;
        }

        if (p->type != TK_IDENT) {
            error_at_token(*head,
                           "Expected identifier in macro argument list");
            macro_free(macro);
            return true;    // found MACRO but error
        }

        if (!macro_add_arg(macro, p->value.str_value)) {
            // error already reported
            macro_free(macro);
            return true;    // found MACRO but error
        }

        p = p->next;
        if (p && p->type == TK_COMMA) {
            p = p->next; // skip comma
        }
    }

    if (have_parens) {
        if (!p || p->type != TK_RIGHT_PAREN) {
            error_at_token(*head,
                           "Expected ')' to close macro argument list");
            macro_free(macro);
            return true;    // found MACRO but error
        }
    }

    if (p && p->type != TK_EOL) {
        error_at_token(*head, "Extra text after macro definition '%s'", p->text);
        macro_free(macro);
        return true;    // found MACRO but error
    }

    if (!preproc_macro_add(&pp->macros, macro)) {
        // error already reported and macro released by preproc_macro_add
        return true;    // found MACRO but error
    }

    // collect body of the macro until ENDM
    Token* line_tokens = NULL;
    while (true) {
        // read one line of macro body
        if (!collect_line_unexpanded(pp, &line_tokens)) {
            error_at_filename(macro->filename, macro->line_num,
                              "Unexpected end of file while collecting macro body");

            tokens_free_all(&line_tokens);
            return true;    // found MACRO but error
        }

        // check for ENDM directive
        p = line_tokens;
        if (parse_endm(&p)) {   // end of body
            tokens_free_all(&line_tokens);
            break;
        }

        // copy the line tokens to macro->tokens
        for (p = line_tokens; p; p = p->next) {
            Token* new_token = token_clone(p);
            DL_APPEND(macro->tokens, new_token);
        }

        tokens_free_all(&line_tokens);
    }

    return true; // found MACRO and processed it
}

static bool process_macro_usage(Preproc* pp, Token** head) {
    Token* args[MAX_MACRO_ARGS] = { 0 };
    int num_args = 0;
    MacroArg* arg_table = NULL;
    Token* replacement_tokens = NULL;

    Token* p = *head;

    // collect optional label before macro usage
    const char* label = NULL;
    if (p && p->type == TK_IDENT &&
            p->next && p->next->type == TK_COLON) {
        label = p->value.str_value;
        p = p->next->next; // skip label and colon
    }
    else if (p && p->type == TK_DOT &&
             p->next && p->next->type == TK_IDENT) {
        label = p->next->value.str_value;
        p = p->next->next; // skip dot and label
    }

    // next token must be a macro name (identifier)
    if (!p || p->type != TK_IDENT) {
        return false;   // not a macro usage
    }

    Macro* macro = preproc_macro_lookup(&pp->macros, p->value.str_value);
    if (!macro) {
        return false;   // not a macro usage
    }
    for (int i = 0; i < pp->input_depth; i++) {
        if (pp->input_stack[i].macro == macro) {
            error_at_token(p, "Recursive macro call '%s'", macro->name);
            return true;
        }
    }
    p = p->next;

    // collect the macro arguments if any
    int nesting = 0;
    bool have_parens = p && p->type == TK_LEFT_PAREN;
    if (have_parens) {
        p = p->next;
    }

    Token* cur_arg = NULL;
    while (p && p->type != TK_EOL) {
        if (p->type == TK_LEFT_PAREN) {
            nesting++;
        }
        else if (p->type == TK_RIGHT_PAREN) {
            if (nesting > 0) {
                nesting--;
            }
            else if (have_parens) {
                have_parens = false;
                p = p->next;
                break;
            }
            else {
                error_at_token(*head, "Unmatched ')' in macro arguments");
                goto fail;
            }
        }
        else if (p->type == TK_COMMA && nesting == 0) {
            if (num_args >= MAX_MACRO_ARGS) {
                error_at_token(*head, "Too many macro arguments, max %d",
                               MAX_MACRO_ARGS);
                goto fail;
            }
            args[num_args++] = cur_arg;
            cur_arg = NULL;

            p = p->next; // skip the comma
            continue;
        }

        // append token to current argument
        Token* new_token = token_clone(p);
        DL_APPEND(cur_arg, new_token);
        p = p->next;
    }

    if (have_parens || nesting != 0) {
        error_at_token(*head, "Unmatched '(' in macro arguments");
        goto fail;
    }
    if (p && p->type != TK_EOL) {
        error_at_token(*head, "Extra text after macro arguments '%s'", p->text);
        goto fail;
    }

    if (cur_arg) {
        if (num_args >= MAX_MACRO_ARGS) {
            error_at_token(*head, "Too many macro arguments, max %d",
                           MAX_MACRO_ARGS);
            goto fail;
        }
        args[num_args++] = cur_arg;
        cur_arg = NULL;
    }

    // check argument arity
    if (num_args != macro->num_args) {
        error_at_token(*head, "Macro '%s' expects %d arguments, got %d",
                       macro->name, macro->num_args, num_args);
        goto fail;
    }

    // make a hash table of macro arguments for easy lookup
    for (int i = 0; i < macro->num_args; i++) {
        MacroArg* arg = xnew(MacroArg);
        arg->name = macro->args[i];
        arg->tokens = args[i];
        HASH_ADD_STR(arg_table, name, arg);
    }
    num_args = 0; // reset num_args to avoid double free

    // create the replacement list of tokens, replacing macro arguments
    // with their values

    // first collect the label if present
    if (label) {
        Token* label_token = xnew(Token);
        label_token->type = TK_IDENT;
        label_token->text = spool_add(label);
        label_token->value.str_value = label_token->text;
        label_token->filename = (*head)->filename;
        label_token->line_num = (*head)->line_num;
        DL_APPEND(replacement_tokens, label_token);

        Token* colon_token = xnew(Token);
        colon_token->type = TK_COLON;
        colon_token->text = spool_add(":");
        colon_token->filename = (*head)->filename;
        colon_token->line_num = (*head)->line_num;
        DL_APPEND(replacement_tokens, colon_token);

        Token* eol_token = xnew(Token);
        eol_token->type = TK_EOL;
        eol_token->text = spool_add("\n");
        eol_token->filename = (*head)->filename;
        eol_token->line_num = (*head)->line_num;
        DL_APPEND(replacement_tokens, eol_token);
    }

    // then collect the macro body, replacing arguments with their values
    bool at_bol = true;
    for (Token* t = macro->tokens; t != NULL; t = t->next) {
        // process LOCAL directive
        if (at_bol && t->keyword == KW_LOCAL) {
            t = t->next;
            while (t && t->type == TK_IDENT) {
                // generate a unique label for the local symbol
                static int count = 0;
                const char* orig_name = t->value.str_value;
                UT_string* new_name_buf;
                utstring_new(new_name_buf);
                utstring_printf(new_name_buf, "%s_%d", t->value.str_value, ++count);
                const char* new_name = spool_add(utstring_body(new_name_buf));
                utstring_free(new_name_buf);

                // create a new token for the local symbol
                Token* new_token = token_clone(t);
                new_token->text = new_name;
                new_token->value.str_value = new_name;

                // add to replacement table
                MacroArg* existing = NULL;
                HASH_FIND_STR(arg_table, orig_name, existing);
                if (existing) {
                    error_at_token(t, "Local symbol '%s' already defined",
                                   orig_name);
                    goto fail;
                }

                MacroArg* arg = xnew(MacroArg);
                arg->name = orig_name;
                DL_APPEND(arg->tokens, new_token);
                HASH_ADD_STR(arg_table, name, arg);

                t = t->next;

                if (t && t->type == TK_COMMA) {
                    t = t->next; // skip comma
                    continue;
                }

                if (!t) {
                    break;
                }

                if (t->type != TK_EOL) {
                    error_at_token(t, "Extra text after LOCAL '%s'", t->text);
                    goto fail;
                }
            }
            continue;
        }

        if (t->type == TK_IDENT) {
            MacroArg* arg = NULL;
            HASH_FIND_STR(arg_table, t->value.str_value, arg);
            if (arg != NULL) {
                // replace with argument tokens
                for (Token* arg_t = arg->tokens;
                        arg_t != NULL;
                        arg_t = arg_t->next
                    ) {
                    Token* new_token = token_clone(arg_t);
                    DL_APPEND(replacement_tokens, new_token);
                }
                continue;
            }
        }

        // copy token as is
        Token* new_token = token_clone(t);
        DL_APPEND(replacement_tokens, new_token);

        at_bol = (t->type == TK_EOL);
    }

    // delete the argument hash table
    MacroArg* arg, * tmp;
    HASH_ITER(hh, arg_table, arg, tmp) {
        HASH_DEL(arg_table, arg);
        tokens_free_all(&arg->tokens);
        xfree(arg);
    }

    // push macro replacement tokens to the input stack
    if (!preproc_push_macro(pp, macro->name, replacement_tokens)) {
        // error already reported
        goto fail;
    }
    pp->input_stack[pp->input_depth - 1].macro = macro;
    tokens_free_all(&replacement_tokens);

    return true;    // found macro usage

fail:
    for (int i = 0; i < num_args; i++) {
        tokens_free_all(&args[i]);
    }
    tokens_free_all(&cur_arg);

    HASH_ITER(hh, arg_table, arg, tmp) {
        HASH_DEL(arg_table, arg);
        tokens_free_all(&arg->tokens);
        xfree(arg);
    }

    tokens_free_all(&replacement_tokens);

    return true;    // found macro usage but error
}

bool preproc_next_line(Preproc* pp, Token** line_tokens) {
    while (true) {
        if (!collect_line(pp, line_tokens)) {
            break;
        }

        // process condional directives first
        if (process_if(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }
        if (process_elseif(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }
        if (process_else(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }
        if (process_endif(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }
        if (process_ifdef(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }
        if (process_ifndef(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }
        if (process_elseifdef(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }
        if (process_elseifndef(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        // check if we are inside a false IF block, if so skip this line
        if (pp->if_depth > 0 && !pp->if_stack[pp->if_depth - 1].emitting) {
            // inside a false IF block, skip this line
            tokens_free_all(line_tokens);
            continue;
        }

        // check if we are in a macro after EXITM was called
        if (pp->input_depth > 0 &&
                pp->input_stack[pp->input_depth - 1].exitm_called) {
            // inside a macro after EXITM was called, skip this line
            tokens_free_all(line_tokens);
            continue;
        }

        // process EQU/DEFC before DEFINE
        if (process_equ(pp, line_tokens)) {
            // EQU is interpreted to generate a variable and
            // returned to the assember for further processing
            return true;
        }

        if (process_defc(pp, line_tokens)) {
            // DEFC is interpreted to generate a variable and
            // returned to the assember for further processing
            return true;
        }

        // process DEFINE
        bool modified_line = false;
        if (process_define(pp, line_tokens, &modified_line)) {
            if (!modified_line) { // rewrite DEFINE as DEFC
                tokens_free_all(line_tokens);
                continue;
            }
        }

        modified_line = false;
        if (process_undef(pp, line_tokens, &modified_line)) {
            if (!modified_line) { // rewrite #undef as UNDEF
                tokens_free_all(line_tokens);
                continue;
            }
        }

        // process all other directives after DEFINE

        if (process_include(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        // MACRO definition
        if (process_macro_definition(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        // MACRO usage
        if (process_macro_usage(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        return true;
    }

    // no more input, check if there are IF-ENDIF blocks that were not closed
    if (pp->if_depth > 0) {
        IfFrame* frame = &pp->if_stack[pp->if_depth - 1];
        if (frame && frame->filename) {
            error_at_filename(frame->filename, frame->line_num,
                              "Unclosed IF-ENDIF block in file");
        }
    }

    return false;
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

    // dump symbols and macros
    defines_dump(&pp->defines, fp);
    macros_dump(&pp->macros, fp);

    preproc_free(pp);
}
