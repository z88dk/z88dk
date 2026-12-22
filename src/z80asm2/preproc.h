//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "const_symbols.h"
#include "cpu.h"
#include "float.h"
#include "lexer.h"
#include "options.h"
#include "uthash.h"

// maximum number of macro arguments
#define MAX_MACRO_ARGS      64

// hash table entry for macro argument
typedef struct MacroArg {
    const char* name;           // in string pool
    Token* tokens;              // owns the tokens for this argument
    UT_hash_handle hh;
} MacroArg;

MacroArg* macro_arg_new(const char* name, Token* tokens);
void macro_arg_free(MacroArg* arg);

MacroArg* macro_args_new(void);
void  macro_args_free_all(MacroArg** arg_table);
MacroArg* macro_args_lookup(MacroArg** arg_table, const char* name);
MacroArg* macro_args_add(MacroArg** arg_table, MacroArg* arg);

typedef enum {
    DEFINE_CONST,
    DEFINE_DEFL,
} DefineType;

// defined symbols (#define, DEFINE, -D)
typedef struct Define {
    DefineType type;            // DEFL can be overwritten, CONST cannot
    const char* name;           // stored in string pool
    int num_args;               // number of arguments, 0 for no args
    const char* args[MAX_MACRO_ARGS];  // argument names, stored in string pool
    Token* tokens;              // replacement tokens
    const char* filename;       // stored in string pool
    int line_num;
    bool probing;
    UT_hash_handle hh;          // makes this structure hashable
} Define;

Define* define_new(DefineType type, const char* name,
                   const char* filename, int line_num);
bool define_add_arg(Define* define, const char* arg_name);
void define_free(Define* define);
void defines_free_all(Define** head);
void defines_dump(Define** head);

// macros
typedef struct Macro {
    const char* name;           // stored in string pool
    int num_args;               // number of arguments, 0 for no args
    const char* args[MAX_MACRO_ARGS];  // argument names, stored in string pool
    Token* tokens;              // replacement tokens
    const char* filename;       // stored in string pool
    int line_num;
    bool probing;
    UT_hash_handle hh;          // makes this structure hashable
} Macro;

Macro* macro_new(const char* name, const char* filename, int line_num);
bool macro_add_arg(Macro* macro, const char* arg_name);
void macro_free(Macro* macro);
void macros_free_all(Macro** head);
void macros_dump(Macro** head);

// type of input
typedef enum {
    INPUT_FILE,
    INPUT_MACRO,
} InputType;

typedef enum {
    LOC_ORIGINAL,               // report original source line
    LOC_LINE,                   // LINE was called, report new location
    LOC_C_LINE,                 // C_LINE was called, report new location
} LocState;

// entry of the input stack
typedef struct InputEntry {
    InputType type;             // type of input
    Token* tokens;              // linked list of tokens for this input
    Token* cur_token;           // current token being processed
    const char* filename;       // source file, in string pool
    const char* dir;            // directory of the file, in string pool
    const char* macro_name;     // macro name, in string pool
    const Macro* macro;         // reference to macro definition
    bool exitm_called;          // true if EXITM was called in this macro
    LocState loc_state;         // state of location reporting
    const char* loc_filename;   // location filename, in string pool
    int loc_line_num_offset;    // value to add to physical line for LOC_LINE
    int loc_line_num_fixed;     // line number for LOC_C_LINE
} InputEntry;

// IF-stack entry for nested #if, #ifdef, #ifndef, #else, #elif, #endif
typedef struct IfFrame {
    const char* filename;       // location where struct started
    int line_num;
    bool parent_active;         // whether outer levels are active
    bool emitting;              // currently emitting lines
    bool branch_taken;          // some IF/ELIF already matched
    bool seen_else;             // ELSE already encountered
} IfFrame;

// preprocessor state
typedef struct Preproc {
    // current CPU and FLOAT types defined in the command line
    // and by SETCPU, SETFLOAT
    CpuType cpu_type;
    FloatType float_type;

    // input stack
    InputEntry* input_stack;
    size_t stack_size;
    size_t stack_capacity;

    // list of defines
    Define* defines;

    // macros
    Macro* macros;

    // constants from options and from DEFC/EQU
    ConstSymbol* defcs;

    // nested IF stack for #if, #ifdef, #ifndef, #else, #elif, #endif
    IfFrame* if_stack;
    size_t if_stack_size;
    size_t if_stack_capacity;

    // refer to the constants and includes from the command line options
    // weak pointer, do not free
    FileEntry* includes;
} Preproc;

Preproc* preproc_new(CpuType cpu_type, FloatType float_type,
                     ConstSymbol* const_symbols, FileEntry* includes);
void preproc_free(Preproc* preproc);
bool preproc_push_file(Preproc* preproc, const char* filename,
                       const char* parent_filename, int parent_line_num);
bool preproc_push_macro(Preproc* preproc, const char* macro_name,
                        const Token* tokens);
void preproc_pop(Preproc* preproc);

// Takes ownership of define, including when redefinition is rejected.
bool preproc_define_add(Define** defines, Define* define);
Define* preproc_define_lookup(Define** defines, const char* name);

// Takes ownership of macro, including when redefinition is rejected.
bool preproc_macro_add(Macro** macros, Macro* macro);
Macro* preproc_macro_lookup(Macro** macros, const char* name);

// Returns ownership of the next logical line.
// Caller must free the returned token list.
bool preproc_next_line(Preproc* preproc,
                       Token** line_tokens);

// Do not treat block entries as EQU directives.
bool preproc_next_block_line(Preproc* preproc,
                             Token** line_tokens);

// preprocess a file and dump the result to the given file handle
void preproc_dump(const char* filename,
                  CpuType cpu_type, FloatType float_type,
                  ConstSymbol* const_symbols, FileEntry* includes);
