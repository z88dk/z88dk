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
// Macro argument table
//-----------------------------------------------------------------------------
MacroArg* macro_arg_new(const char* name, Token* tokens) {
    MacroArg* arg = xnew(MacroArg);
    arg->name = spool_add(name);
    arg->tokens = tokens_clone_all(tokens);
    return arg;
}

void macro_arg_free(MacroArg* arg) {
    tokens_free_all(&arg->tokens);
    xfree(arg);
}

MacroArg* macro_args_new(void) {
    return NULL; // empty hash table
}

void macro_args_free_all(MacroArg** arg_table) {
    MacroArg* arg, * tmp;
    HASH_ITER(hh, *arg_table, arg, tmp) {
        HASH_DEL(*arg_table, arg);  // delete; head advances to next
        macro_arg_free(arg);
    }
}

MacroArg* macro_args_add(MacroArg** arg_table, MacroArg* arg) {
    MacroArg* existing = NULL;
    HASH_FIND_STR(*arg_table, arg->name, existing);
    xassert(!existing);

    HASH_ADD_STR(*arg_table, name, arg);
    return arg;
}

MacroArg* macro_args_lookup(MacroArg** arg_table, const char* name) {
    MacroArg* arg = NULL;
    HASH_FIND_STR(*arg_table, name, arg);
    return arg;
}

//-----------------------------------------------------------------------------
// Preprocessor define
//-----------------------------------------------------------------------------
Define* define_new(DefineType type, const char* name,
                   const char* filename, int line_num) {
    Define* define = xnew(Define);
    define->type = type;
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

void defines_dump(Define** head) {
    Define* define, * tmp;
    HASH_ITER(hh, *head, define, tmp) {
        printf("Define at %s:%d: %s",
               define->filename, define->line_num, define->name);
        if (define->num_args > 0) {
            printf("(");
            for (int i = 0; i < define->num_args; i++) {
                printf("%s", define->args[i]);
                if (i < define->num_args - 1) {
                    printf(", ");
                }
            }
            printf(")");
        }
        printf(" = %s\n", tokens_to_string(define->tokens));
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

void macros_dump(Macro** head) {
    Macro* macro, * tmp;
    HASH_ITER(hh, *head, macro, tmp) {
        printf("Macro at %s:%d: %s",
               macro->filename, macro->line_num, macro->name);
        if (macro->num_args > 0) {
            printf("(");
            for (int i = 0; i < macro->num_args; i++) {
                printf("%s", macro->args[i]);
                if (i < macro->num_args - 1) {
                    printf(", ");
                }
            }
            printf(")");
        }
        printf(":\n%s\nENDM\n", tokens_to_string(macro->tokens));
    }
}

//-----------------------------------------------------------------------------
// CPU and FLOAT defines
//-----------------------------------------------------------------------------
static void set_cpu_defines(Preproc* pp, CpuType cpu_type,
                            const char* filename, int line_num) {
    // remove all cpu defines
    DefineEntry* defines = all_cpu_defines();
    DefineEntry* entry;
    DL_FOREACH(defines, entry) {
        Define* define;
        HASH_FIND_STR(pp->defines, entry->define, define);
        if (define) {
            HASH_DEL(pp->defines, define);
            define_free(define);
        }
    }
    define_entries_free_all(&defines);

    // add cpu defines for the selected cpu
    defines = cpu_defines(cpu_type);
    DL_FOREACH(defines, entry) {
        // remove if it already exists
        Define* define;
        HASH_FIND_STR(pp->defines, entry->define, define);
        if (define != NULL) {   // delete entry
            HASH_DEL(pp->defines, define);
            define_free(define);
        }

        // add
        define = define_new(DEFINE_CONST, entry->define,
                            filename, line_num);
        Token* one_token = xnew(Token);
        one_token->type = TK_INT;
        one_token->text = spool_add("1");
        one_token->value.int_value = 1;
        one_token->filename = filename;
        one_token->line_num = line_num;
        DL_APPEND(define->tokens, one_token);

        HASH_ADD_STR(pp->defines, name, define);
    }
    define_entries_free_all(&defines);
}

static void set_float_defines(Preproc* pp, FloatType float_type,
                              const char* filename, int line_num) {
    // remove all float defines
    DefineEntry* defines = all_float_defines();
    DefineEntry* entry;
    DL_FOREACH(defines, entry) {
        Define* define;
        HASH_FIND_STR(pp->defines, entry->define, define);
        if (define) {
            HASH_DEL(pp->defines, define);
            define_free(define);
        }
    }
    define_entries_free_all(&defines);

    // add float defines for the selected float type
    defines = float_defines(float_type);
    DL_FOREACH(defines, entry) {
        // remove if it already exists
        Define* define;
        HASH_FIND_STR(pp->defines, entry->define, define);
        if (define != NULL) {   // delete entry
            HASH_DEL(pp->defines, define);
            define_free(define);
        }

        // add
        define = define_new(DEFINE_CONST, entry->define,
                            filename, line_num);
        Token* one_token = xnew(Token);
        one_token->type = TK_INT;
        one_token->text = spool_add("1");
        one_token->value.int_value = 1;
        one_token->filename = filename;
        one_token->line_num = line_num;
        DL_APPEND(define->tokens, one_token);

        HASH_ADD_STR(pp->defines, name, define);
    }
    define_entries_free_all(&defines);
}

//-----------------------------------------------------------------------------
// Preproc life time
//-----------------------------------------------------------------------------
Preproc* preproc_new(CpuType cpu_type, FloatType float_type,
                     ConstSymbol* const_symbols, FileEntry* includes) {
    Preproc* pp = xnew(Preproc);

    // CPU and FLOAT types
    pp->cpu_type = cpu_type;
    set_cpu_defines(pp, cpu_type, "<built-in>", 0);

    pp->float_type = float_type;
    set_float_defines(pp, float_type, "<built-in>", 0);

    // copy weak pointers to const_symbols and includes from options
    pp->includes = includes;

    // copy command line -D constants to defines, so that they are
    // expanded as macros
    ConstSymbol* c_sym, *c_tmp;
    HASH_ITER(hh, const_symbols, c_sym, c_tmp) {
        // create new symbol
        Define* p_sym = define_new(DEFINE_CONST, c_sym->name,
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
    while (pp->stack_size > 0) {
        preproc_pop(pp);
    }
    xfree(pp->input_stack);
    xfree(pp->if_stack);
    defines_free_all(&pp->defines);
    macros_free_all(&pp->macros);
    const_symbols_free_all(&pp->defcs);
    xfree(pp);
}

void preproc_pop(Preproc* pp) {
    if (pp->stack_size == 0) {
        error("Preprocessor input stack underflow");
        return;
    }

    // free tokens
    InputEntry* entry = &pp->input_stack[--pp->stack_size];
    tokens_free_all(&entry->tokens);
}

bool preproc_define_add(Define** defines, Define* define) {
    Define* existing;
    HASH_FIND_STR(*defines, define->name, existing);
    if (existing) {
        error_at_filename(define->filename, define->line_num,
                          "Symbol '%s' already defined at %s:%d",
                          define->name, existing->filename, existing->line_num);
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
                          "Macro '%s' already defined at %s:%d",
                          macro->name, existing->filename, existing->line_num);
        return false;
    }

    HASH_ADD_STR(*macros, name, macro);
    return true;
}

Macro* preproc_macro_lookup(Macro** macros, const char* name) {
    if (!macros || !name) {
        return NULL;
    }

    Macro* macro = NULL;
    HASH_FIND_STR(*macros, name, macro);
    return macro;
}

// looks for a file in the parent directories of the current input files
// returns NULL if not found, or the full path in string pool if found
static const char* find_in_input_stack(Preproc* pp, const char* filename) {
    for (size_t i = pp->stack_size; i > 0; i--) {
        InputEntry* entry = &pp->input_stack[i - 1];
        if (entry->type == INPUT_FILE) {
            const char* full_path = spool_printf("%s/%s", entry->dir, filename);
            if (file_is_regular(full_path)) {
                return  full_path;
            }
        }
    }
    return NULL;
}

// find file in include path
static const char* find_in_includes(Preproc* pp, const char* filename) {
    FileEntry* entry = NULL;
    DL_FOREACH(pp->includes, entry) {
        const char* full_path = spool_printf("%s/%s", entry->filename, filename);
        if (file_is_regular(full_path)) {
            return full_path;
        }
    }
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
    const char* found_filename = find_in_includes(pp, filename);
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
    VECTOR_GROW(pp->input_stack, pp->stack_size, pp->stack_capacity, InputEntry);
    InputEntry* entry = &pp->input_stack[pp->stack_size++];
    entry->type = INPUT_FILE;
    entry->tokens = tokens;
    entry->cur_token = tokens;
    entry->filename = spool_add(filename);
    entry->dir = spool_add(file_dirname(filename));
    entry->macro_name = NULL;
    entry->macro = NULL;
    entry->exitm_called = false;
    entry->loc_state = LOC_ORIGINAL;
    entry->loc_filename = entry->filename;
    entry->loc_line_num_offset = 0;
    entry->loc_line_num_fixed = 0;

    return true;
}

bool preproc_push_macro(Preproc* pp, const char* macro_name,
                        const Token* tokens) {
    // add new entry
    VECTOR_GROW(pp->input_stack, pp->stack_size, pp->stack_capacity, InputEntry);
    InputEntry* entry = &pp->input_stack[pp->stack_size++];
    entry->type = INPUT_MACRO;
    entry->tokens = tokens_clone_all(tokens);
    entry->cur_token = entry->tokens;
    entry->filename = NULL;
    entry->dir = NULL;
    entry->macro_name = spool_add(macro_name);
    entry->macro = NULL;
    entry->exitm_called = false;
    entry->loc_state = LOC_ORIGINAL;
    entry->loc_filename = NULL;
    entry->loc_line_num_offset = 0;
    entry->loc_line_num_fixed = 0;

    return true;
}

//-----------------------------------------------------------------------------
// Preproc token scanning
//-----------------------------------------------------------------------------
static InputEntry* cur_entry(Preproc* pp) {
    if (pp->stack_size == 0) {
        return NULL;
    }
    return &pp->input_stack[pp->stack_size - 1];
}

static InputEntry* top_file_entry(Preproc* pp) {
    for (size_t i = pp->stack_size; i > 0; i--) {
        InputEntry* entry = &pp->input_stack[i - 1];
        if (entry->type == INPUT_FILE) {
            return entry;
        }
    }
    return NULL;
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
    for (size_t i = pp->stack_size; i > 0; i--) {
        if (pp->input_stack[i - 1].cur_token != NULL) {
            return pp->input_stack[i - 1].cur_token;
        }
    }
    return NULL;
}

static void next_token(Preproc* pp) {
    for (size_t i = pp->stack_size; i > 0; i--) {
        InputEntry* entry = &pp->input_stack[i - 1];
        if (entry->cur_token != NULL) {
            entry->cur_token = entry->cur_token->next;
            return;
        }
    }
}

//-----------------------------------------------------------------------------
// Preproc line scanning and macro expansion
//-----------------------------------------------------------------------------
static bool match_keyword(const Token** cursor, Keyword keyword) {
    const Token* p = *cursor;

    if (p && p->keyword == keyword) {
        *cursor = p->next;
        return true;
    }

    if (p && p->type == TK_HASH &&
            p->next && p->next->keyword == keyword) {
        *cursor = p->next->next;
        return true;
    }

    return false;
}

static bool is_directive(const Token* p, Keyword keyword) {
    return match_keyword(&p, keyword);  // don't advance caller's cursor
}

static bool match_eol(const Token* cursor, Keyword keyword) {
    const Token* p = cursor;
    if (!p || p->type == TK_EOL) {
        return true;
    }

    error_at_token(cursor, "Expected end of line after %s, got '%s'",
                   keyword_to_string(keyword), p->text);

    return false;
}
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
                                  "Too many macro arguments, max %d",
                                  MAX_MACRO_ARGS);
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
    MacroArg* arg_table = macro_args_new();
    for (int i = 0; i < define->num_args; i++) {
        MacroArg* arg = macro_arg_new(define->args[i], args[i]);
        macro_args_add(&arg_table, arg);
        tokens_free_all(&args[i]); // free the original argument tokens
    }

    // create the replacement list of tokens, replacing macro arguments
    // with their values
    Token* replacement_tokens = NULL;
    for (Token* t = define->tokens;
            t != NULL && t->type != TK_EOL;
            t = t->next
        ) {
        if (t->type == TK_HASH && t->next && t->next->type == TK_IDENT) {
            MacroArg* arg = macro_args_lookup(&arg_table, t->next->value.str_value);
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
            MacroArg* arg = macro_args_lookup(&arg_table, t->value.str_value);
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
    macro_args_free_all(&arg_table);

    return replacement_tokens;
}

static bool is_define(const Token* tokens) {
    const Token* p = tokens;

    // find #DEFINE or DEFINE
    if (match_keyword(&p, KW_DEFINE) ||
            match_keyword(&p, KW_DEFL) ||
            match_keyword(&p, KW_UNDEF) ||
            match_keyword(&p, KW_UNDEFINE) ||
            (p && p->type == TK_IDENT &&
             p->next && p->next->keyword == KW_DEFL)) {
        return true;
    }

    return false;
}

static bool is_ifdef(const Token* tokens) {
    const Token* p = tokens;

    // find #IFDEF or IFDEF
    if (match_keyword(&p, KW_IFDEF) ||
            match_keyword(&p, KW_IFNDEF) ||
            match_keyword(&p, KW_ELIFDEF) ||
            match_keyword(&p, KW_ELIFNDEF) ||
            match_keyword(&p, KW_ELSEIFDEF) ||
            match_keyword(&p, KW_ELSEIFNDEF)) {
        return true;
    }

    return false;
}

static bool macro_in_stack(Preproc* pp, const char* macro_name) {
    for (size_t i = 0; i < pp->stack_size; i++) {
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
                !is_define(*line_tokens ? *line_tokens : token) &&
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

            const char* paste_text = spool_printf("%s%s",
                                                  left_token->text, right_token->text);

            Token* pasted_tokens = NULL;
            bool paste_ok = scan_text(&pasted_tokens,
                                      paste_text,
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
// Expressions
//-----------------------------------------------------------------------------
static bool pp_probe_expr(Preproc* pp, const Token* cursor, int* result) {
    // probe the expression to see if it can be evaluated as a constant
    ExprEvalContext ctx = { 0 };
    ctx.probe_const = true;
    ctx.defines = pp->defines;
    ctx.const_symbols = pp->defcs;
    return expr_eval_tokens(cursor, &ctx, result);
}

static bool pp_if_expr(Preproc* pp, const Token* cursor, int* result) {
    // probe the IF expression to see if it can be evaluated as a constant
    ExprEvalContext ctx = { 0 };
    ctx.undef_is_zero = true;
    ctx.defines = pp->defines;
    ctx.const_symbols = pp->defcs;
    return expr_eval_tokens(cursor, &ctx, result);
}

static bool pp_expr(Preproc* pp, const Token* cursor, int* result) {
    // probe the IF expression to see if it can be evaluated as a constant
    ExprEvalContext ctx = { 0 };
    ctx.defines = pp->defines;
    ctx.const_symbols = pp->defcs;
    return expr_eval_tokens(cursor, &ctx, result);
}

static bool pp_define_is_const(Preproc* pp, const char* name, int* result) {
    Define* define = preproc_define_lookup(&pp->defines, name);
    if (define == NULL || define->probing) {
        return false;
    }

    define->probing = true;
    bool is_const = pp_probe_expr(pp, define->tokens, result);
    define->probing = false;
    return is_const;
}

static bool pp_is_defined(Preproc* pp, const char* name) {
    ConstSymbol* symbol = const_symbols_lookup(&pp->defcs, name);
    if (symbol != NULL) {
        return true;
    }

    Define* define = preproc_define_lookup(&pp->defines, name);
    if (define != NULL) {
        return true;
    }

    return false;
}

//-----------------------------------------------------------------------------
// Preproc directives processing
//-----------------------------------------------------------------------------
static bool process_include(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #INCLUDE or INCLUDE
    if (!match_keyword(&p, KW_INCLUDE)) {
        return false;   // not INCLUDE
    }

    // check arguments
    if (!p || p->type != TK_STR) {
        error_at_token(*head, "Expected filename after INCLUDE");
        return true;    // found INCLUDE but error
    }
    const Token* filename_tok = p;
    const char* filename = filename_tok->value.str_value;
    p = p->next;

    if (!match_eol(p, KW_INCLUDE)) {
        // error already reported
        return true;    // found INCLUDE but error
    }

    // check for recursive includes
    for (size_t i = pp->stack_size; i > 0; i--) {
        InputEntry* entry = &pp->input_stack[i - 1];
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

static bool process_binary(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #BINARY or BINARY or #INCBIN or INCBIN
    if (!match_keyword(&p, KW_BINARY) &&
            !match_keyword(&p, KW_INCBIN)) {
        return false;   // not BINARY or INCBIN
    }

    // check arguments
    if (!p || p->type != TK_STR) {
        error_at_token(*head, "Expected filename after BINARY");
        return true;    // found BINARY or INCBIN but error
    }
    const Token* filename_tok = p;
    const char* filename = filename_tok->value.str_value;
    p = p->next;

    if (!match_eol(p, KW_BINARY)) {
        // error already reported
        return true;    // found BINARY or INCBIN but error
    }

    // search file current dir, -I path and parent dirs
    const char* found_filename = find_source_file(pp, filename,
                                 (*head)->filename, (*head)->line_num);
    if (!found_filename) {
        // error already reported
        return true;    // found BINARY or INCBIN but error
    }

    // open file
    FILE* fp = fopen(found_filename, "rb");
    if (fp == NULL) {
        error_at_token(*head, "Cannot open binary file '%s'", found_filename);
        return true;    // found BINARY or INCBIN but error
    }

    // check for zero length file
    fseek(fp, 0, SEEK_END);
    size_t file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (file_size == 0) {
        fclose(fp);
        error_at_token(*head, "Binary file '%s' is empty", found_filename);
        return true;    // found BINARY or INCBIN but error
    }

    // build DEFB tokens for the binary file
    Token* defb_tokens = NULL;
    Token* defb_token = xnew(Token);
    defb_token->type = TK_IDENT;
    defb_token->keyword = KW_DEFB;
    defb_token->text = spool_add("DEFB");
    defb_token->value.str_value = defb_token->text;
    defb_token->filename = (*head)->filename;
    defb_token->line_num = (*head)->line_num;
    DL_APPEND(defb_tokens, defb_token);

    for (size_t i = 0; i < file_size; i++) {
        if (i > 0) {
            Token* comma_token = xnew(Token);
            comma_token->type = TK_COMMA;
            comma_token->text = spool_add(",");
            comma_token->filename = (*head)->filename;
            comma_token->line_num = (*head)->line_num;
            DL_APPEND(defb_tokens, comma_token);
        }

        int byte = fgetc(fp);
        if (byte == EOF) {
            fclose(fp);
            error_at_token(*head, "Error reading binary file '%s'", found_filename);
            tokens_free_all(&defb_tokens);
            return true;    // found BINARY or INCBIN but error
        }

        Token* byte_token = xnew(Token);
        byte_token->type = TK_INT;
        byte_token->text = format_number(byte);
        byte_token->value.int_value = byte;
        byte_token->filename = (*head)->filename;
        byte_token->line_num = (*head)->line_num;
        DL_APPEND(defb_tokens, byte_token);
    }

    Token* eol_token = xnew(Token);
    eol_token->type = TK_EOL;
    eol_token->text = spool_add("\n");
    eol_token->filename = (*head)->filename;
    eol_token->line_num = (*head)->line_num;
    DL_APPEND(defb_tokens, eol_token);

    fclose(fp);
    preproc_push_macro(pp, "BINARY", defb_tokens);
    tokens_free_all(&defb_tokens);

    return true;
}

static bool recognize_define(const Token** cursor, Define** result) {
    const Token* p = *cursor;
    *result = NULL;

    // find #DEFINE or DEFINE
    if (!match_keyword(&p, KW_DEFINE)) {
        return false;   // not DEFINE
    }

    // must have a name
    if (!p || p->type != TK_IDENT) {
        error_at_token(*cursor, "Expected identifier after DEFINE");
        return true;
    }

    *result = define_new(DEFINE_CONST, p->value.str_value,
                         p->filename, p->line_num);
    *cursor = p;
    return true;
}

static bool parse_define_formal_params(Define* define, const Token** cursor,
                                       const Token* head) {
    const Token* p = *cursor;

    // check if there's a '(' immediately after the name for macro arguments
    if (p->next && p->next->type == TK_LEFT_PAREN &&
            p->column + p->length == p->next->column
       ) {
        p = p->next->next;
        while (p && p->type != TK_RIGHT_PAREN) {
            if (p->type != TK_IDENT) {
                error_at_token(head,
                               "Expected identifier in macro argument list");
                return false;
            }

            if (!define_add_arg(define, p->value.str_value)) {
                return false;
            }

            p = p->next;
            if (p && p->type == TK_COMMA) {
                p = p->next; // skip comma
            }
        }

        if (!p || p->type != TK_RIGHT_PAREN) {
            error_at_token(head,
                           "Expected ')' to close macro argument list");
            return false;
        }
    }

    *cursor = p->next;
    return true;
}

static void collect_define_body(Define* define, const Token* p,
                                const char* filename, int line_num) {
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
}

static bool rewrite_define_constant(Preproc* pp, Define* define,
                                    Token** head, bool* modified_line) {
    const char* name = define->name;
    const char* filename = (*head)->filename;
    int line_num = (*head)->line_num;

    int value = 0;
    if (pp_define_is_const(pp, name, &value)) {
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

        return true;
    }

    return false;
}

static bool process_define(Preproc* pp, Token** head, bool* modified_line) {
    const Token* p = *head;

    Define* define = NULL;
    if (!recognize_define(&p, &define)) {
        return false;
    }

    if (!define) {
        return true;
    }

    if (!parse_define_formal_params(define, &p, *head)) {
        define_free(define);
        return true;
    }

    collect_define_body(define, p, (*head)->filename, (*head)->line_num);
    if (!preproc_define_add(&pp->defines, define)) {
        define_free(define);
        return true;
    }

    return !rewrite_define_constant(pp, define, head, modified_line);
}

static bool process_undef(Preproc* pp, Token** head, bool* modified_line) {
    const Token* p = *head;
    const char* filename = p ? p->filename : NULL;
    int line_num = p ? p->line_num : 0;

    // find #UNDEF or UNDEF
    if (!match_keyword(&p, KW_UNDEF) &&
            !match_keyword(&p, KW_UNDEFINE)
       ) {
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
    if (!match_eol(p, KW_UNDEF)) {
        // error already reported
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
    const Token* p = *head;

    // first token must be an identifier
    if (!p || p->type != TK_IDENT) {
        return false;   // not EQU
    }
    const Token* name_token = p;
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
    if (!pp_probe_expr(pp, p, &value)) {
        return true;   // EQU passed to assembler for further processing
    }

    // add to pp->defines, check for redefinition
    const_symbols_add(&pp->defcs, name_token->value.str_value, value,
                      name_token->filename, name_token->line_num);

    return true; // found EQU and defined constant
}

static bool process_defc(Preproc* pp, Token** head) {
    const Token* p = *head;

    // first token must be DEFC
    if (!p || p->keyword != KW_DEFC) {
        return false;   // not DEFC
    }
    p = p->next;

    // next there must be an identifier
    if (!p || p->type != TK_IDENT) {
        return false;   // not DEFC
    }
    const Token* name_token = p;
    p = p->next;

    // next there must be a '='
    if (!p || p->type != TK_EQUAL) {
        return false;   // not DEFC
    }
    p = p->next;

    // check if expression evaluates to a constant
    int value = 0;
    if (!pp_probe_expr(pp, p, &value)) {
        return true;   // DEFC passed to assembler for further processing
    }

    // add to pp->defines, check for redefinition
    const_symbols_add(&pp->defcs, name_token->value.str_value, value,
                      name_token->filename, name_token->line_num);

    return true; // found DEFC and defined constant
}

static bool process_if(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #IF or IF
    if (!match_keyword(&p, KW_IF)) {
        return false;   // not IF
    }

    // check if there is an expression after IF
    if (!p || p->type == TK_EOL) {
        error_at_token(*head, "Missing expression after IF");
        return true;    // found IF but error
    }

    // check if expression evaluates to a constant
    int value = 0;
    if (!pp_if_expr(pp, p, &value)) {
        // error already reported
        return true;    // found IF but error
    }

    // push new IF frame
    VECTOR_GROW(pp->if_stack, pp->if_stack_size, pp->if_stack_capacity, IfFrame);
    IfFrame* frame = &pp->if_stack[pp->if_stack_size];
    frame->filename = (*head)->filename;
    frame->line_num = (*head)->line_num;
    frame->parent_active =
        (pp->if_stack_size == 0) || pp->if_stack[pp->if_stack_size - 1].emitting;
    frame->emitting = frame->parent_active && (value != 0);
    frame->branch_taken = frame->emitting;
    frame->seen_else = false;
    pp->if_stack_size++;

    return true; // found IF and processed it
}

static bool process_ifdef(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #IFDEF or IFDEF
    if (!match_keyword(&p, KW_IFDEF) ) {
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
    if (!match_eol(p, KW_IFDEF)) {
        // error already reported
        return true;    // found IFDEF but error
    }

    // push new IF frame
    VECTOR_GROW(pp->if_stack, pp->if_stack_size, pp->if_stack_capacity, IfFrame);
    IfFrame* frame = &pp->if_stack[pp->if_stack_size];
    frame->filename = (*head)->filename;
    frame->line_num = (*head)->line_num;
    frame->parent_active =
        (pp->if_stack_size == 0) || pp->if_stack[pp->if_stack_size - 1].emitting;
    frame->emitting = frame->parent_active && pp_is_defined(pp, name);
    frame->branch_taken = frame->emitting;
    frame->seen_else = false;
    pp->if_stack_size++;

    return true; // found IFDEF and processed it
}

static bool process_ifndef(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #IFNDEF or IFNDEF
    if (!match_keyword(&p, KW_IFNDEF)) {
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
    if (!match_eol(p, KW_IFNDEF)) {
        // error already reported
        return true;    // found IFNDEF but error
    }

    // push new IF frame
    VECTOR_GROW(pp->if_stack, pp->if_stack_size, pp->if_stack_capacity, IfFrame);
    IfFrame* frame = &pp->if_stack[pp->if_stack_size];
    frame->filename = (*head)->filename;
    frame->line_num = (*head)->line_num;
    frame->parent_active =
        (pp->if_stack_size == 0) || pp->if_stack[pp->if_stack_size - 1].emitting;
    frame->emitting = frame->parent_active && !pp_is_defined(pp, name);
    frame->branch_taken = frame->emitting;
    frame->seen_else = false;
    pp->if_stack_size++;

    return true; // found IFNDEF and processed it
}

static bool process_elseif(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #ELSEIF or ELSEIF
    if (!match_keyword(&p, KW_ELSEIF) &&
            !match_keyword(&p, KW_ELIF)
       ) {
        return false;   // not ELSEIF
    }

    // check if there is an expression after ELSEIF
    if (!p || p->type == TK_EOL) {
        error_at_token(*head, "Missing expression after ELSEIF");
        return true;    // found ELSEIF but error
    }

    // check if we are inside an IF block
    if (pp->if_stack_size == 0) {
        error_at_token(*head, "ELSEIF without matching IF");
        return true;    // found ELSEIF but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_stack_size - 1];
    if (frame->seen_else) {
        error_at_token(*head, "ELSEIF after ELSE");
        return true;    // found ELSEIF but error
    }

    // check if expression evaluates to a constant
    int value = 0;
    if (!pp_if_expr(pp, p, &value)) {
        // error already reported
        return true;    // found ELSEIF but error
    }

    // update emitting state based on parent and branch taken
    frame->emitting = frame->parent_active && !frame->branch_taken && (value != 0);
    frame->branch_taken |= frame->emitting;

    return true; // found ELSEIF and processed it
}

static bool process_elseifdef(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #ELSEIFDEF or ELSEIFDEF

    if (!match_keyword(&p, KW_ELSEIFDEF) &&
            !match_keyword(&p, KW_ELIFDEF)
       ) {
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
    if (!match_eol(p, KW_ELSEIFDEF)) {
        // error already reported
        return true;    // found ELSEIFDEF but error
    }

    // check if we are inside an IF block
    if (pp->if_stack_size == 0) {
        error_at_token(*head, "ELSEIFDEF without matching IF");
        return true;    // found ELSEIFDEF but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_stack_size - 1];
    if (frame->seen_else) {
        error_at_token(*head, "ELSEIFDEF after ELSE");
        return true;    // found ELSEIFDEF but error
    }

    // update emitting state based on parent and branch taken
    frame->emitting = frame->parent_active &&
                      !frame->branch_taken &&
                      pp_is_defined(pp, name);
    frame->branch_taken |= frame->emitting;

    return true; // found ELSEIFDEF and processed it
}

static bool process_elseifndef(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #ELSEIFNDEF or ELSEIFNDEF
    if (!match_keyword(&p, KW_ELSEIFNDEF) &&
            !match_keyword(&p, KW_ELIFNDEF)
       ) {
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
    if (!match_eol(p, KW_ELSEIFNDEF)) {
        // error already reported
        return true;    // found ELSEIFNDEF but error
    }

    // check if we are inside an IF block
    if (pp->if_stack_size == 0) {
        error_at_token(*head, "ELSEIFNDEF without matching IF");
        return true;    // found ELSEIFNDEF but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_stack_size - 1];
    if (frame->seen_else) {
        error_at_token(*head, "ELSEIFNDEF after ELSE");
        return true;    // found ELSEIFNDEF but error
    }

    // update emitting state based on parent and branch taken
    frame->emitting = frame->parent_active &&
                      !frame->branch_taken &&
                      !pp_is_defined(pp, name);
    frame->branch_taken |= frame->emitting;
    return true; // found ELSEIFNDEF and processed it
}

static bool process_else(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #ELSE or ELSE
    if (!match_keyword(&p, KW_ELSE)) {
        return false;   // not ELSE
    }

    // check if there is extra text after ELSE
    if (!match_eol(p, KW_ELSE)) {
        // error already reported
        return true;    // found ELSE but error
    }

    // check if we are inside an IF block
    if (pp->if_stack_size == 0) {
        error_at_token(*head, "ELSE without matching IF");
        return true;    // found ELSE but error
    }

    IfFrame* frame = &pp->if_stack[pp->if_stack_size - 1];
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
    const Token* p = *head;
    // find #ENDIF or ENDIF
    if (!match_keyword(&p, KW_ENDIF)) {
        return false;   // not ENDIF
    }

    // check if there is extra text after ENDIF
    if (!match_eol(p, KW_ENDIF)) {
        // error already reported
        return true;    // found ENDIF but error
    }

    // check if we are inside an IF block
    if (pp->if_stack_size == 0) {
        error_at_token(*head, "ENDIF without matching IF");
        return true;    // found ENDIF but error
    }
    pp->if_stack_size--;

    return true; // found ENDIF and processed it
}

static bool parse_endm(const Token** cursor) {
    const Token* p = *cursor;

    // find #ENDM or ENDM
    if (!match_keyword(&p, KW_ENDM)) {
        return false;   // not ENDM
    }

    // check if there is extra text after ENDM
    if (!match_eol(p, KW_ENDM)) {
        // error already reported
    }

    *cursor = p;
    return true;
}

static bool parse_endr(const Token** cursor) {
    const Token* p = *cursor;

    // find #ENDR or ENDR
    if (!match_keyword(&p, KW_ENDR)) {
        return false;   // not ENDR
    }

    // check if there is extra text after ENDR
    if (!match_eol(p, KW_ENDR)) {
        // error already reported
    }

    *cursor = p;
    return true;
}

static bool parse_local(const Token** cursor, const char** names, int* count) {
    const Token* p = *cursor;

    // find LOCAL
    if (!match_keyword(&p, KW_LOCAL)) {
        return false;   // not LOCAL
    }

    // collect local variable names
    *count = 0;
    if (!p || p->type != TK_IDENT) {
        error_at_token(*cursor, "Expected identifier after LOCAL");
        goto fail_true;   // found LOCAL but error
    }

    while (p && p->type == TK_IDENT) {
        // collect name
        if (*count >= MAX_MACRO_ARGS) {
            error_at_token(*cursor,
                           "Too many local symbols, max %d", MAX_MACRO_ARGS);
            goto fail_true;   // found LOCAL but error
        }
        names[*count] = p->value.str_value;
        (*count)++;

        p = p->next;
        if (p && p->type == TK_COMMA) {
            p = p->next; // skip comma
            if (!p || p->type != TK_IDENT) {
                error_at_token(*cursor, "Expected identifier after ',' in LOCAL");
                goto fail_true;   // found LOCAL but error
            }
            continue;
        }
        break;
    }

    // check if there is extra text after LOCAL
    if (!match_eol(p, KW_LOCAL)) {
        // error already reported
    }

fail_true:
    while (p && p->type != TK_EOL) {
        p = p->next; // skip to end of line
    }
    *cursor = p;
    return true;    // found LOCAL but error
}

static bool recognize_macro_definition(const Token** cursor,
                                       const char** name) {
    const Token* p = *cursor;
    *name = NULL;
    if (p && p->type == TK_IDENT &&
            p->next && p->next->keyword == KW_MACRO) {
        *name = p->value.str_value;
        p = p->next->next;
    }
    else if (match_keyword(&p, KW_MACRO)) {
        if (!p || p->type != TK_IDENT) {
            error_at_token(*cursor, "Expected identifier after MACRO");
            return true;
        }
        *name = p->value.str_value;
        p = p->next;
    }
    else {
        return false;
    }

    *cursor = p;
    return true;
}

static bool collect_macro_formal_params(Macro* macro, const Token* p,
                                        const Token* head) {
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
            error_at_token(head,
                           "Expected identifier in macro argument list");
            return false;
        }

        if (!macro_add_arg(macro, p->value.str_value)) {
            return false;
        }

        p = p->next;
        if (p && p->type == TK_COMMA) {
            p = p->next; // skip comma
        }
    }

    if (have_parens) {
        if (!p || p->type != TK_RIGHT_PAREN) {
            error_at_token(head,
                           "Expected ')' to close macro argument list");
            return false;
        }
    }

    if (!match_eol(p, KW_MACRO)) {
        // error already reported
        return false;
    }
    return true;
}

static bool is_macro_definition(const Token* p) {
    if (match_keyword(&p, KW_MACRO)) {
        return true;
    }
    return p && p->type == TK_IDENT && p->next &&
           p->next->keyword == KW_MACRO;
}

static bool collect_macro_body(Preproc* pp, Macro* macro) {
    Token* line_tokens = NULL;
    int nesting = 0;
    while (true) {
        // read one line of macro body
        if (!collect_line_unexpanded(pp, &line_tokens)) {
            error_at_filename(macro->filename, macro->line_num,
                              "Unexpected end of file while collecting macro body");

            tokens_free_all(&line_tokens);
            return false;
        }

        const Token* p = line_tokens;
        if (is_macro_definition(p)) {
            nesting++;
        }
        else if (is_directive(p, KW_ENDM)) {
            if (nesting == 0) {
                parse_endm(&p);
                tokens_free_all(&line_tokens);
                break;
            }
            nesting--;
        }

        // copy the line tokens to macro->tokens
        for (p = line_tokens; p; p = p->next) {
            Token* new_token = token_clone(p);
            DL_APPEND(macro->tokens, new_token);
        }

        tokens_free_all(&line_tokens);
    }
    return true;
}

static bool process_macro_definition(Preproc* pp, Token** head) {
    const Token* p = *head;
    const char* name = NULL;
    if (!recognize_macro_definition(&p, &name)) {
        return false;
    }
    if (!name) {
        return true;
    }

    Macro* macro = macro_new(name, (*head)->filename, (*head)->line_num);
    if (!collect_macro_formal_params(macro, p, *head)) {
        macro_free(macro);
        return true;
    }
    if (!preproc_macro_add(&pp->macros, macro)) {
        macro_free(macro);
        return true;
    }
    collect_macro_body(pp, macro);
    return true;
}

static const char* collect_macro_label(const Token** cursor) {
    const Token* p = *cursor;
    const char* label = NULL;
    if (p && p->type == TK_IDENT &&
            p->next && p->next->type == TK_COLON) {
        label = p->value.str_value;
        p = p->next->next;
    }
    else if (p && p->type == TK_DOT &&
             p->next && p->next->type == TK_IDENT) {
        label = p->next->value.str_value;
        p = p->next->next;
    }

    *cursor = p;
    return label;
}

static bool recognize_macro_call(Preproc* pp, const Token** cursor,
                                 Macro** result) {
    const Token* p = *cursor;

    if (!p || p->type != TK_IDENT || p->value.str_value == NULL) {
        return false;
    }

    Macro* macro = preproc_macro_lookup(&pp->macros, p->value.str_value);
    if (!macro) {
        return false;
    }

    for (size_t i = 0; i < pp->stack_size; i++) {
        if (pp->input_stack[i].macro == macro) {
            error_at_token(p, "Recursive macro call '%s'", macro->name);
            *result = NULL;
            return true;
        }
    }

    *result = macro;
    *cursor = p->next;
    return true;
}

static bool collect_macro_call_args(const Token* p, const Token* head,
                                    Token** args, int* num_args) {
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
                error_at_token(head, "Unmatched ')' in macro arguments");
                goto fail;
            }
        }
        else if (p->type == TK_COMMA && nesting == 0) {
            if (*num_args >= MAX_MACRO_ARGS) {
                error_at_token(head, "Too many macro arguments, max %d",
                               MAX_MACRO_ARGS);
                goto fail;
            }
            args[(*num_args)++] = cur_arg;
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
        error_at_token(head, "Unmatched '(' in macro arguments");
        goto fail;
    }

    if (!match_eol(p, KW_MACRO)) {
        // error already reported
        goto fail;
    }

    if (cur_arg) {
        if (*num_args >= MAX_MACRO_ARGS) {
            error_at_token(head, "Too many macro arguments, max %d",
                           MAX_MACRO_ARGS);
            goto fail;
        }
        args[(*num_args)++] = cur_arg;
    }

    return true;

fail:
    tokens_free_all(&cur_arg);
    return false;
}

static bool build_macro_arg_table(const Macro* macro, const Token* head,
                                  Token** args, int num_args,
                                  MacroArg** arg_table) {
    if (num_args != macro->num_args) {
        error_at_token(head, "Macro '%s' expects %d arguments, got %d",
                       macro->name, macro->num_args, num_args);
        return false;
    }

    for (int i = 0; i < macro->num_args; i++) {
        MacroArg* arg = macro_arg_new(macro->args[i], args[i]);
        macro_args_add(arg_table, arg);
        tokens_free_all(&args[i]);
    }

    return true;
}

static void expand_macro_label(const char* label, const Token* head,
                               Token** replacement) {
    Token* replacement_tokens = *replacement;
    if (label) {
        Token* label_token = xnew(Token);
        label_token->type = TK_IDENT;
        label_token->text = spool_add(label);
        label_token->value.str_value = label_token->text;
        label_token->filename = head->filename;
        label_token->line_num = head->line_num;
        DL_APPEND(replacement_tokens, label_token);

        Token* colon_token = xnew(Token);
        colon_token->type = TK_COLON;
        colon_token->text = spool_add(":");
        colon_token->filename = head->filename;
        colon_token->line_num = head->line_num;
        DL_APPEND(replacement_tokens, colon_token);

        Token* eol_token = xnew(Token);
        eol_token->type = TK_EOL;
        eol_token->text = spool_add("\n");
        eol_token->filename = head->filename;
        eol_token->line_num = head->line_num;
        DL_APPEND(replacement_tokens, eol_token);
    }

    *replacement = replacement_tokens;
}

static bool expand_macro_body(const Token* tokens, MacroArg** arg_table_ptr,
                              Token** replacement) {
    MacroArg* arg_table = *arg_table_ptr;
    Token* replacement_tokens = *replacement;

    bool at_bol = true;
    for (const Token* t = tokens; t != NULL; t = t->next) {
        // process LOCAL directive
        const char* local_names[MAX_MACRO_ARGS] = { 0 };
        int local_count = 0;

        const Token* t0 = t;
        if (at_bol && parse_local(&t, local_names, &local_count)) {
            static int count = 0;

            // generate a unique label for each local symbol
            for (int i = 0; i < local_count; i++) {
                const char* orig_name = local_names[i];
                const char* new_name = spool_printf("%s_%d", local_names[i], ++count);

                // create a new token for the local symbol
                Token* new_token = xnew(Token);
                new_token->type = TK_IDENT;
                new_token->text = new_name;
                new_token->value.str_value = new_name;
                new_token->filename = t0->filename;
                new_token->line_num = t0->line_num;

                // add to replacement table
                MacroArg* existing = macro_args_lookup(&arg_table, orig_name);
                if (existing) {
                    error_at_token(t, "Local symbol '%s' already defined",
                                   orig_name);
                    xfree(new_token);
                    goto fail;
                }

                MacroArg* arg = macro_arg_new(orig_name, new_token);
                macro_args_add(&arg_table, arg);
                xfree(new_token);  // the token is now owned by the arg table
            }
            continue;
        }

        if (t->type == TK_IDENT) {
            MacroArg* arg = macro_args_lookup(&arg_table, t->value.str_value);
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
    *arg_table_ptr = arg_table;
    *replacement = replacement_tokens;
    return true;

fail:
    *arg_table_ptr = arg_table;
    *replacement = replacement_tokens;
    return false;
}

static bool process_macro_usage(Preproc* pp, Token** head) {
    const Token* p = *head;
    const char* label = collect_macro_label(&p);

    Macro* macro = NULL;
    if (!recognize_macro_call(pp, &p, &macro)) {
        return false;
    }

    if (!macro) {
        return true;
    }

    Token* args[MAX_MACRO_ARGS] = { 0 };
    int num_args = 0;
    MacroArg* arg_table = macro_args_new();
    Token* replacement_tokens = NULL;

    if (!collect_macro_call_args(p, *head, args, &num_args) ||
            !build_macro_arg_table(macro, *head, args, num_args, &arg_table)) {
        for (int i = 0; i < num_args; i++) {
            tokens_free_all(&args[i]);
        }

        return true;
    }

    expand_macro_label(label, *head, &replacement_tokens);
    bool expanded = expand_macro_body(macro->tokens, &arg_table,
                                      &replacement_tokens);

    macro_args_free_all(&arg_table);

    if (expanded && preproc_push_macro(pp, macro->name, replacement_tokens)) {
        pp->input_stack[pp->stack_size - 1].macro = macro;
    }

    tokens_free_all(&replacement_tokens);
    return true;
}

static bool process_defl(Preproc* pp, Token** head) {
    const Token* p = *head;

    // name DEFL value OR DEFL name = value
    const char* name = NULL;
    if (p && p->type == TK_IDENT &&
            p->next && p->next->keyword == KW_DEFL
       ) {
        name = p->value.str_value;
        p = p->next->next;
    }
    else if (match_keyword(&p, KW_DEFL)) {
        if (!p || p->type != TK_IDENT) {
            error_at_token(*head, "Missing identifier after DEFL");
            return true;    // found DEFL but error
        }
        name = p->value.str_value;
        p = p->next;
    }
    else {
        return false;   // not DEFL
    }

    // then an optional '='
    if (p && p->type == TK_EQUAL) {
        p = p->next;
    }

    // get current value of the symbol, if defined
    Token* cur_value_tokens = NULL;
    Define* define = preproc_define_lookup(&pp->defines, name);
    if (define != NULL) {
        if (define->type != DEFINE_DEFL) {
            error_at_token(*head,
                           "Symbol '%s' already defined as a different type", name);
            return true;    // found DEFL but error
        }
        cur_value_tokens = define->tokens;
    }

    // collect the expression tokens for the value, replacing the own value
    // if already defined
    Token* value_tokens = NULL;
    for (; p && p->type != TK_EOL; p = p->next) {
        if (p->type == TK_IDENT && strcmp(p->value.str_value, name) == 0) {
            // replace with current value tokens
            for (Token* t = cur_value_tokens; t != NULL; t = t->next) {
                Token* new_token = token_clone(t);
                DL_APPEND(value_tokens, new_token);
            }
        }
        else {
            Token* new_token = token_clone(p);
            DL_APPEND(value_tokens, new_token);
        }
    }

    // if the value tokens are empty, define as 1
    if (value_tokens == NULL) {
        Token* one_token = xnew(Token);
        one_token->type = TK_INT;
        one_token->text = spool_add("1");
        one_token->value.int_value = 1;
        one_token->filename = (*head)->filename;
        one_token->line_num = (*head)->line_num;
        DL_APPEND(value_tokens, one_token);
    }

    // try to parse the value tokens as an expression and evaluate it
    p = value_tokens;
    int result = 0;
    if (!pp_probe_expr(pp, p, &result)) {
        // expression not constant, discard parse and store the tokens as is
    }
    else {
        // create a new define with the evaluated value
        tokens_free_all(&value_tokens);
        Token* value_token = xnew(Token);
        value_token->type = TK_INT;
        value_token->text = format_number(result);
        value_token->value.int_value = result;
        value_token->filename = (*head)->filename;
        value_token->line_num = (*head)->line_num;
        DL_APPEND(value_tokens, value_token);
    }

    // create the define and add it to the defines list
    if (define == NULL) {
        define = define_new(DEFINE_DEFL, name,
                            (*head)->filename, (*head)->line_num);
        if (!preproc_define_add(&pp->defines, define)) {
            // error already reported
            tokens_free_all(&value_tokens);
            define_free(define);
            return true;    // found DEFL but error
        }
    }

    // replace define's tokens with the new value tokens
    tokens_free_all(&define->tokens);
    define->tokens = value_tokens;

    return true; // found DEFL and defined label as constant
}

static bool collect_rept_body(Preproc* pp, Token** body,
                              const char* filename, int line_num
                             ) {
    *body = NULL;
    Token* line_tokens = NULL;
    int nesting = 0;
    while (true) {
        // read one line of REPT body
        if (!collect_line_unexpanded(pp, &line_tokens)) {
            error_at_filename(filename, line_num,
                              "Unexpected end of file while collecting REPT body");

            tokens_free_all(body);
            tokens_free_all(&line_tokens);
            return false;
        }

        if (is_directive(line_tokens, KW_REPT) ||
                is_directive(line_tokens, KW_REPTI) ||
                is_directive(line_tokens, KW_REPTC)) {
            nesting++;
        }
        else if (is_directive(line_tokens, KW_ENDR)) {
            if (nesting == 0) {
                const Token* p = line_tokens;
                parse_endr(&p);
                tokens_free_all(&line_tokens);
                break;
            }
            nesting--;
        }

        // copy the line tokens to body
        for (Token* p = line_tokens; p; p = p->next) {
            Token* new_token = token_clone(p);
            DL_APPEND(*body, new_token);
        }

        tokens_free_all(&line_tokens);
    }

    return true;
}

static bool process_rept(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #REPT or REPT
    if (!match_keyword(&p, KW_REPT)) {
        return false;   // not REPT
    }

    // check if there is an expression after REPT
    if (!p || p->type == TK_EOL) {
        error_at_token(*head, "Missing expression after REPT");
        return true;    // found REPT but error
    }

    // check if expression evaluates to a constant
    int repeat_count = 0;
    if (!pp_expr(pp, p, &repeat_count)) {
        // error already reported
        return true;    // found REPT but error
    }

    // collect the REPT block tokens until #ENDR or ENDR
    Token* body = NULL;
    if (!collect_rept_body(pp, &body, (*head)->filename, (*head)->line_num)) {
        // error already reported
        return true; // found REPT but error
    }

    // build the expanded token list for the REPT block
    Token* expanded_tokens = NULL;

    // build the hash table for local symbols in the REPT block
    MacroArg* arg_table = macro_args_new();

    for (int i = 0; i < repeat_count; i++) {
        // expand the REPT block body with the current iteration index
        Token* body_expanded = NULL;
        if (!expand_macro_body(body, &arg_table, &body_expanded)) {
            tokens_free_all(&body_expanded);
            tokens_free_all(&body);
            tokens_free_all(&expanded_tokens);
            macro_args_free_all(&arg_table);
            return true; // found REPT but error
        }

        // copy the expanded body tokens to the final expanded token list
        for (Token* t = body_expanded; t; t = t->next) {
            Token* new_token = token_clone(t);
            DL_APPEND(expanded_tokens, new_token);
        }
        tokens_free_all(&body_expanded);

        // delete the local symbols from the arg_table for the next iteration
        macro_args_free_all(&arg_table);
    }

    tokens_free_all(&body);

    if (!preproc_push_macro(pp, "", expanded_tokens)) {
        // error already reported
        tokens_free_all(&expanded_tokens);
        return true; // found REPT but error
    }

    tokens_free_all(&expanded_tokens);
    return true; // found REPT and processed it
}

static bool process_repti(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #REPTI or REPTI
    if (!match_keyword(&p, KW_REPTI)) {
        return false;   // not REPTI
    }

    // require an identifier after REPTI
    if (!p || p->type != TK_IDENT) {
        error_at_token(*head, "Missing identifier after REPTI");
        return true;    // found REPTI but error
    }
    const char* var_name = p->value.str_value;
    p = p->next;

    // require a comma
    if (!p || p->type != TK_COMMA) {
        error_at_token(*head, "Missing comma after identifier in REPTI");
        return true;    // found REPTI but error
    }
    p = p->next;

    // collect a list of expressions after the comma
    Token* args[MAX_MACRO_ARGS] = { 0 };
    int num_args = 0;
    if (!collect_macro_call_args(p, *head, args, &num_args)) {
        return true;    // found REPTI but error
    }

    // collect the REPT block tokens until #ENDR or ENDR
    Token* body = NULL;
    if (!collect_rept_body(pp, &body, (*head)->filename, (*head)->line_num)) {
        // error already reported
        return true; // found REPT but error
    }

    // build the expanded token list for the REPT block
    Token* expanded_tokens = NULL;

    // build the hash table for local symbols in the REPT block
    MacroArg* arg_table = macro_args_new();

    for (int i = 0; i < num_args; i++) {
        // set the current iteration index variable in the arg_table
        MacroArg* existing = macro_args_lookup(&arg_table, var_name);
        if (existing) {
            tokens_free_all(&existing->tokens);
            existing->tokens = args[i];     // take ownership of the tokens
            args[i] = NULL; // prevent double free
        }
        else {
            MacroArg* arg = macro_arg_new(var_name, args[i]);
            macro_args_add(&arg_table, arg);
            tokens_free_all(&args[i]); // take ownership of the tokens
        }

        // expand the REPT block body with the current iteration index
        Token* body_expanded = NULL;
        if (!expand_macro_body(body, &arg_table, &body_expanded)) {
            tokens_free_all(&body_expanded);
            tokens_free_all(&body);
            tokens_free_all(&expanded_tokens);
            macro_args_free_all(&arg_table);
            return true; // found REPT but error
        }

        // copy the expanded body tokens to the final expanded token list
        for (Token* t = body_expanded; t; t = t->next) {
            Token* new_token = token_clone(t);
            DL_APPEND(expanded_tokens, new_token);
        }
        tokens_free_all(&body_expanded);

        // delete the local symbols from the arg_table for the next iteration
        macro_args_free_all(&arg_table);
    }

    tokens_free_all(&body);

    if (!preproc_push_macro(pp, "", expanded_tokens)) {
        // error already reported
        tokens_free_all(&expanded_tokens);
        return true; // found REPT but error
    }

    tokens_free_all(&expanded_tokens);
    return true; // found REPT and processed it
}

static bool process_reptc(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #REPTC or REPTC
    if (!match_keyword(&p, KW_REPTC)) {
        return false;   // not REPTC
    }

    // require an identifier after REPTC
    if (!p || p->type != TK_IDENT) {
        error_at_token(*head, "Missing identifier after REPTC");
        return true;    // found REPTC but error
    }
    const char* var_name = p->value.str_value;
    p = p->next;

    // require a comma
    if (!p || p->type != TK_COMMA) {
        error_at_token(*head, "Missing comma after identifier in REPTC");
        return true;    // found REPTC but error
    }
    p = p->next;

    // needs an argument list
    if (!p || p->type == TK_EOL) {
        error_at_token(*head, "Missing argument list in REPTC");
        return true; // found REPTC but error
    }

    // collect the string composed by the tokens after the comma
    UT_string* iter_text = NULL;
    utstring_new(iter_text);
    for (; p && p->type != TK_EOL; p = p->next) {
        if (p->type == TK_STR) {
            utstring_printf(iter_text, "%s", p->value.str_value);
        }
        else {
            utstring_printf(iter_text, "%s", p->text);
        }
    }

    // colect the REPT block tokens until #ENDR or ENDR
    Token* body = NULL;
    if (!collect_rept_body(pp, &body, (*head)->filename, (*head)->line_num)) {
        // error already reported
        return true; // found REPTC but error
    }

    // build the expanded token list for the REPT block
    Token* expanded_tokens = NULL;

    // build the hash table for local symbols in the REPT block
    MacroArg* arg_table = macro_args_new();

    for (int i = 0; i < (int)utstring_len(iter_text); i++) {
        int c = (unsigned char)utstring_body(iter_text)[i];

        // set the current iteration index variable in the arg_table
        MacroArg* existing = macro_args_lookup(&arg_table, var_name);
        if (existing) {
            // mutate the existing token to hold the new character
            existing->tokens->text = spool_printf("%d", c);
            existing->tokens->value.int_value = c;
        }
        else {
            Token* new_token = xnew(Token);
            new_token->type = TK_INT;
            new_token->text = spool_printf("%d", c);
            new_token->value.int_value = c;
            new_token->filename = (*head)->filename;
            new_token->line_num = (*head)->line_num;

            MacroArg* arg = macro_arg_new(var_name, new_token);
            macro_args_add(&arg_table, arg);
            xfree(new_token); // macro_arg_new owns a clone, not the original
        }

        // expand the REPT block body with the current iteration index
        Token* body_expanded = NULL;
        if (!expand_macro_body(body, &arg_table, &body_expanded)) {
            tokens_free_all(&body_expanded);
            tokens_free_all(&body);
            tokens_free_all(&expanded_tokens);
            macro_args_free_all(&arg_table);
            utstring_free(iter_text);
            return true; // found REPT but error
        }

        // copy the expanded body tokens to the final expanded token list
        for (Token* t = body_expanded; t; t = t->next) {
            Token* new_token = token_clone(t);
            DL_APPEND(expanded_tokens, new_token);
        }
        tokens_free_all(&body_expanded);

        // delete the local symbols from the arg_table for the next iteration
        macro_args_free_all(&arg_table);
    }

    utstring_free(iter_text);
    tokens_free_all(&body);

    if (!preproc_push_macro(pp, "", expanded_tokens)) {
        // error already reported
        tokens_free_all(&expanded_tokens);
        return true; // found REPT but error
    }

    tokens_free_all(&expanded_tokens);
    return true; // found REPT and processed it
}

static bool process_exitm(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #EXITM or EXITM
    if (!match_keyword(&p, KW_EXITM)) {
        return false;   // not EXITM
    }

    // check if there is extra text after EXITM
    if (!match_eol(p, KW_EXITM)) {
        // error already reported
        return true;   // found EXITM but error
    }

    // mark the current macro as having called EXITM
    if (pp->stack_size > 0 &&
            pp->input_stack[pp->stack_size - 1].type == INPUT_MACRO
       ) {
        pp->input_stack[pp->stack_size - 1].exitm_called = true;
    }
    else {
        error_at_token(*head, "EXITM outside of macro");
    }

    return true;
}

bool process_error(Preproc* pp, Token** head) {
    (void)pp;
    const Token* p = *head;

    // find #ERROR or ERROR
    if (!match_keyword(&p, KW_ERROR)) {
        return false;   // not ERROR
    }

    // need one string argument after ERROR
    if (!p || p->type != TK_STR) {
        error_at_token(*head, "Missing string argument after ERROR");
        return true;    // found ERROR but error
    }
    const char* message = p->value.str_value;
    p = p->next;

    // check if there is extra text after ERROR
    if (!match_eol(p, KW_ERROR)) {
        // error already reported
        return true;    // found ERROR but error
    }

    // report the error message
    error_at_token(*head, "%s", message);

    return true;
}

static bool process_assert(Preproc* pp, Token** head) {
    (void)pp;
    const Token* p = *head;

    // find #ASSERT or ASSERT
    if (!match_keyword(&p, KW_ASSERT)) {
        return false;   // not ASSERT
    }

    // parse the expression after ASSERT
    Expr* expr = expr_new();
    if (!expr_parse_tokens(expr, &p, false)) {
        // error already reported
        expr_free(expr);
        return true;    // found ASSERT but error
    }

    // evaluate the expression as a constant
    ExprEvalContext ctx = { 0 };
    ctx.defines = pp->defines;
    int result = 0;
    if (!expr_eval(expr, &ctx, &result)) {
        // error already reported
        expr_free(expr);
        return true;    // found ASSERT but error
    }
    expr_free(expr);

    // collect one optional comma and string argument after ASSERT
    const char* message = "Assertion failed";
    if (p && p->type == TK_COMMA &&
            p->next && p->next->type == TK_STR) {
        message = p->next->value.str_value;
        p = p->next->next;
    }

    // check if there is extra text after ASSERT
    if (!match_eol(p, KW_ASSERT)) {
        // error already reported
        return true;    // found ASSERT but error
    }

    // check the assertion result
    if (!result) {
        error_at_token(*head, "%s", message);
    }

    return true;
}

static bool process_line(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #LINE or LINE or # number
    if (match_keyword(&p, KW_LINE)) {
        // found #LINE
    }
    else if (p && p->type == TK_HASH && p->next && p->next->type == TK_INT) {
        // found cpp output of # number
        p = p->next;
    }
    else {
        return false;   // not LINE
    }

    // need one integer argument after LINE
    if (!p || p->type != TK_INT) {
        error_at_token(*head, "Missing integer argument after LINE");
        return true;    // found LINE but error
    }
    int line_num = p->value.int_value;
    p = p->next;

    // accept an optional comma and optional string argument after LINE
    const char* filename = NULL;
    if (p && p->type == TK_COMMA) {
        p = p->next;
    }
    if (p && p->type == TK_STR) {
        filename = p->value.str_value;
        p = p->next;
    }
    // ignore further tokens as cpp writes some other fields

    // get the top file entry of the input stack
    InputEntry* entry = top_file_entry(pp);
    if (!entry) {
        error_at_token(*head, "LINE directive outside of input file");
        return true;    // found LINE but error
    }

    entry->loc_state = LOC_LINE;
    entry->loc_filename = filename ? filename : entry->filename;
    entry->loc_line_num_offset = line_num - ((*head)->line_num + 1);

    return true;
}

static bool process_c_line(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #C_LINE or C_LINE
    if (!match_keyword(&p, KW_C_LINE)) {
        return false;   // not C_LINE
    }

    // need one integer argument after C_LINE
    if (!p || p->type != TK_INT) {
        error_at_token(*head, "Missing integer argument after C_LINE");
        return true;    // found C_LINE but error
    }
    int line_num = p->value.int_value;
    p = p->next;

    // accept an optional comma and optional string argument after C_LINE
    const char* filename = NULL;
    if (p && p->type == TK_COMMA) {
        p = p->next;
    }
    if (p && p->type == TK_STR) {
        filename = p->value.str_value;
        p = p->next;
    }
    // ignore further tokens as cpp writes some other fields

    // get the top file entry of the input stack
    InputEntry* entry = top_file_entry(pp);
    if (!entry) {
        error_at_token(*head, "C_LINE directive outside of input file");
        return true;    // found C_LINE but error
    }

    entry->loc_state = LOC_C_LINE;
    entry->loc_filename = filename ? filename : entry->filename;
    entry->loc_line_num_fixed = line_num;

    return true;
}

static bool process_setcpu(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #SETCPU or SETCPU
    if (!match_keyword(&p, KW_SETCPU)) {
        return false;   // not SETCPU
    }

    // need one identifier argument
    if (!p || p->type != TK_IDENT) {
        error_at_token(*head, "Missing identifier argument after SETCPU");
        return true;    // found SETCPU but error
    }
    const char* cpu_name = p->value.str_value;
    p = p->next;

    // check if there is extra text after SETCPU
    if (!match_eol(p, KW_SETCPU)) {
        // error already reported
        return true;    // found SETCPU but error
    }

    CpuType cpu_type = cpu_type_lookup(cpu_name);
    if (cpu_type == CPU_none) {
        error_at_token(*head, "Invalid CPU type '%s'", cpu_name);
        error_at_token(*head, "Use one of: %s", all_cpu_types());
        return true;    // found SETCPU but error
    }

    // configure the preprocessor for the new CPU
    pp->cpu_type = cpu_type;
    set_cpu_defines(pp, cpu_type, (*head)->filename, (*head)->line_num);

    return true;
}

static bool process_assume_adl(Preproc* pp, Token** head) {
    const Token* p = *head;

    // first tokens must be DOT ASSUME
    if (!(p && p->type == TK_DOT && p->next && p->next->keyword == KW_ASSUME)) {
        return false;   // not ASSUME
    }
    p = p->next->next;

    // next tokens must be ADL EQUAL 0 or 1
    if (!(p && p->keyword == KW_ADL &&
            p->next && p->next->type == TK_EQUAL &&
            p->next->next && (p->next->next->type == TK_INT) &&
            (p->next->next->value.int_value == 0 ||
             p->next->next->value.int_value == 1))) {
        error_at_token(*head, "Expected 'ADL=0' or 'ADL=1' after .ASSUME");
        return true;    // found ASSUME but error
    }
    bool adl_value = (p->next->next->value.int_value == 1);
    p = p->next->next->next;

    // check if there is extra text after ASSUME
    if (!match_eol(p, KW_ASSUME)) {
        // error already reported
        return true;    // found ASSUME but error
    }

    // modify current CPU
    if (pp->cpu_type == CPU_ez80 || pp->cpu_type == CPU_ez80_z80) {
        pp->cpu_type = adl_value ? CPU_ez80_z80 : CPU_ez80;
        set_cpu_defines(pp, pp->cpu_type, (*head)->filename, (*head)->line_num);
    }
    else if (pp->cpu_type == CPU_ez80_strict
             || pp->cpu_type == CPU_ez80_z80_strict) {
        pp->cpu_type = adl_value ? CPU_ez80_z80_strict : CPU_ez80_strict;
        set_cpu_defines(pp, pp->cpu_type, (*head)->filename, (*head)->line_num);
    }
    else {
        error_at_token(*head, ".ASSUME ADL not valid in CPU '%s'",
                       cpu_type_to_string(pp->cpu_type));
    }

    return true;
}

static bool process_setfloat(Preproc* pp, Token** head) {
    const Token* p = *head;

    // find #SETFLOAT or SETFLOAT
    if (!match_keyword(&p, KW_SETFLOAT)) {
        return false;   // not SETFLOAT
    }

    // need one identifier argument
    if (!p || p->type != TK_IDENT) {
        error_at_token(*head, "Missing identifier argument after SETFLOAT");
        return true;    // found SETFLOAT but error
    }
    const char* float_type_name = p->value.str_value;
    p = p->next;

    // check if there is extra text after SETFLOAT
    if (!match_eol(p, KW_SETFLOAT)) {
        // error already reported
        return true;    // found SETFLOAT but error
    }

    FloatType float_type = float_type_lookup(float_type_name);
    if (float_type == FLOAT_none) {
        error_at_token(*head, "Invalid FLOAT type '%s'", float_type_name);
        error_at_token(*head, "Use one of: %s", all_float_types());
        return true;    // found SETFLOAT but error
    }

    // configure the preprocessor for the new FLOAT type
    pp->float_type = float_type;
    set_float_defines(pp, float_type, (*head)->filename, (*head)->line_num);

    return true;
}

static void rewrite_locations(Preproc* pp, Token* line_tokens) {
    // get top most file entry from the input stack
    InputEntry* entry = top_file_entry(pp);
    if (!entry) {
        return; // no file entry found, cannot rewrite locations
    }
    if (entry->loc_state == LOC_ORIGINAL) {
        return; // no rewriting needed
    }

    // get the physical line number of the first token in the line
    int physical_line_num = line_tokens->line_num;

    for (Token* t = line_tokens; t != NULL; t = t->next) {
        switch (entry->loc_state) {
        case LOC_ORIGINAL:
            // no rewriting needed
            break;
        case LOC_LINE:
            t->filename = entry->loc_filename;
            t->line_num = physical_line_num + entry->loc_line_num_offset;
            break;
        case LOC_C_LINE:
            t->filename = entry->loc_filename;
            t->line_num = entry->loc_line_num_fixed;
            break;
        default:
            xassert(0);
            break;
        }
    }
}

static bool preproc_next_line_impl(Preproc* pp, Token** line_tokens,
                                   bool process_equ_directive) {
    while (true) {
        if (!collect_line(pp, line_tokens)) {
            break;
        }

        // rewrite locations
        rewrite_locations(pp, *line_tokens);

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
        if (pp->if_stack_size > 0 &&
                !pp->if_stack[pp->if_stack_size - 1].emitting) {
            // inside a false IF block, skip this line
            tokens_free_all(line_tokens);
            continue;
        }

        // check if we are in a macro after EXITM was called
        if (pp->stack_size > 0 &&
                pp->input_stack[pp->stack_size - 1].exitm_called) {
            // inside a macro after EXITM was called, skip this line
            tokens_free_all(line_tokens);
            continue;
        }

        // process EQU/DEFC before DEFINE
        if (process_equ_directive && process_equ(pp, line_tokens)) {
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

        if (process_binary(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_macro_definition(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_macro_usage(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_defl(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_rept(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_repti(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_reptc(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_exitm(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_error(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_assert(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_line(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_c_line(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_setcpu(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_assume_adl(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        if (process_setfloat(pp, line_tokens)) {
            tokens_free_all(line_tokens);
            continue;
        }

        const Token* p = *line_tokens;
        if (parse_endm(&p)) {
            error_at_token(*line_tokens, "ENDM without matching MACRO");
            tokens_free_all(line_tokens);
            continue;
        }

        p = *line_tokens;
        if (parse_endr(&p)) {
            error_at_token(*line_tokens, "ENDR without matching REPT");
            tokens_free_all(line_tokens);
            continue;
        }

        p = *line_tokens;
        const char* local_names[MAX_MACRO_ARGS] = { 0 };
        int local_count = 0;
        if (parse_local(&p, local_names, &local_count)) {
            error_at_token(*line_tokens, "LOCAL outside of MACRO");
            tokens_free_all(line_tokens);
            continue;
        }

        return true;
    }

    // no more input, check if there are IF-ENDIF blocks that were not closed
    if (pp->if_stack_size > 0) {
        IfFrame* frame = &pp->if_stack[pp->if_stack_size - 1];
        if (frame && frame->filename) {
            error_at_filename(frame->filename, frame->line_num,
                              "Unclosed IF-ENDIF block in file");
        }
    }

    return false;
}

bool preproc_next_line(Preproc* pp, Token** line_tokens) {
    return preproc_next_line_impl(pp, line_tokens, true);
}

bool preproc_next_block_line(Preproc* pp, Token** line_tokens) {
    return preproc_next_line_impl(pp, line_tokens, false);
}

//-----------------------------------------------------------------------------
// Preproc dump
//-----------------------------------------------------------------------------
void preproc_dump(const char* filename,
                  CpuType cpu_type, FloatType float_type,
                  ConstSymbol* const_symbols, FileEntry* includes) {
    // open and start preprocessing of the source file
    Preproc* pp = preproc_new(cpu_type, float_type,
                              const_symbols, includes);
    if (!preproc_push_file(pp, filename, "<command-line>", 0)) {
        // error already reported
        preproc_free(pp);
        return;
    }

    // read line by line
    Token* line_tokens = NULL;
    while (preproc_next_line(pp, &line_tokens)) {
        xassert(line_tokens != NULL);
        printf("%s:%d: %s",
               line_tokens->filename, line_tokens->line_num,
               tokens_to_string(line_tokens));
        tokens_free_all(&line_tokens);
    }

    // dump symbols and macros
    defines_dump(&pp->defines);
    macros_dump(&pp->macros);

    preproc_free(pp);
}
