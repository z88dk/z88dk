//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "cpu.h"
#include "expr.h"
#include "float.h"
#include "lexer.h"
#include <stdbool.h>

//-----------------------------------------------------------------------------
// directives
//-----------------------------------------------------------------------------

// list of names
typedef struct NameEntry {
    const char* name;           // stored in string pool
    struct NameEntry* next, * prev;  // linked list
} NameEntry;

NameEntry* name_entry_new(const char* name);
void name_entry_free(NameEntry* entry);
void name_entry_free_all(NameEntry** head);


// list of floats
typedef struct FloatEntry {
    double value;              // floating-point value
    struct FloatEntry* next, * prev;  // linked list
} FloatEntry;

FloatEntry* float_entry_new(double value);
void float_entry_free(FloatEntry* entry);
void float_entry_free_all(FloatEntry** head);


// list of defgroup entries (enum-like)
typedef struct DefgroupEntry {
    const char* name;           // stored in string pool
    Expr* expr;                 // expression for the name, NULL if none
    struct DefgroupEntry* next, * prev;  // linked list
} DefgroupEntry;

DefgroupEntry* defgroup_entry_new(const char* name);
void defgroup_entry_free(DefgroupEntry* entry);
void defgroup_entry_free_all(DefgroupEntry** head);


// list of defvars entries (struct-like)
typedef enum {
    DS_BYTE,
    DS_WORD,
    DS_PTR,
    DS_QUAD,
} DefvarsType;

typedef struct DefvarsEntry {
    const char* name;           // stored in string pool, optional
    DefvarsType type;           // width of the variable
    Expr* count_expr;           // NULL for a name without storage
    struct DefvarsEntry* next, * prev; // linked list
} DefvarsEntry;

DefvarsEntry* defvars_entry_new(const char* name, DefvarsType type);
void defvars_entry_free(DefvarsEntry* entry);
void defvars_entry_free_all(DefvarsEntry** head);


// list of expressions for DEFB/DEFM directives
typedef struct DefBytes {
    Expr* expr;                 // expression for DEFB, NULL if string value
    const char* str_value;      // string value, NULL if expr
    struct DefBytes* next, * prev;  // linked list
} DefBytes;

DefBytes* def_bytes_new(void);
void def_bytes_free(DefBytes* db);
void def_bytes_free_all(DefBytes** head);


// one directive statement
typedef struct Directive {
    Keyword directive;          // directive keyword
    NameEntry* names;           // module, section, extern, ...
    Expr* exprs;                // org, align, defw, ...
    DefBytes* def_bytes;        // for DEFB, DEFM: sequences of expr or string
    const char* str_value;      // for DEFS n, "string" directive
    DefgroupEntry* defgroup;    // defgroup entries
    DefvarsEntry* defvars;      // defvars entries
    FloatEntry* floats;         // float entries
    Keyword mmu_reg;            // for MMU expr, A
} Directive;

Directive* directive_new(Keyword directive);
void directive_free(Directive* directive);


//-----------------------------------------------------------------------------
// assembly opcodes
//-----------------------------------------------------------------------------
#define MAX_ASM_PREFIXES 3
#define MAX_ASM_OPERANDS 3

// types of operands for assembly instructions
typedef enum {
    OPERAND_NONE,
    OPERAND_REG,        // register, e.g. bc
    OPERAND_INDIRECT,   // indirect, e.g. (bc)
    OPERAND_BASED,      // based addressing, e.g sp+N
    OPERAND_INDEXED,    // indexed addressing, e.g. (ix+N)
    OPERAND_IMM,        // immediate value, e.g. NN
    OPERAND_MEM,        // memory or I/O address, e.g. (NN)
    OPERAND_SEG_MEM,    // memory access with segment register, e.g. (a:NN)
    OPERAND_BIT_OP,     // BIT, RES, SET nn
    OPERAND_ROT_OP,     // RR, RL, ... (ix+D) operation
    OPERAND_AND_OP,     // AND, OR, XOR (hl[']) operation
} OperandType;

typedef struct Operand {
    OperandType type;
    Keyword reg;        // register for reg or indirect operand
    int post_increment; // post-increment value for indirect operand (+1, 0, -1)
    Expr* expr;         // immediate, memory address, offset expression
    Keyword opcode;     // BIT, RES, SET, RR, RL, AND, OR, XOR, ... keyword
} Operand;


typedef struct Opcode {
    Keyword prefixes[MAX_ASM_PREFIXES]; // prefixes for opcode, e.g. altd, ioe, mb, ...
    int num_prefixes;           // number of prefixes
    Keyword opcode;             // opcode type
    Keyword suffix;             // suffix for opcode, e.g. [.]lil, [.]sis, ...
    Keyword flag;               // condition code for conditional instructions
    Operand operands[MAX_ASM_OPERANDS];  // operands for the instruction
    int num_operands;           // number of operands
} Opcode;

Opcode* opcode_new(Keyword opcode);
void opcode_free(Opcode* opcode);


// assembly statement
typedef enum {
    STMT_DIRECTIVE,     // assembler directive
    STMT_OPCODE,        // opcode instruction
    STMT_LABEL,         // label definition
} StmtType;

typedef struct Stmt {
    StmtType type;
    const char* filename;   // source location
    int line_num;
    union {
        Directive* dir;     // directive statement
        Opcode* opc;        // opcode statement
        const char* label;  // label name, stored in string pool
    } stmt;
    struct Stmt* next, * prev;  // linked list
} Stmt;

Stmt* stmt_new(StmtType type, const char* filename, int line_num);
void stmt_free(Stmt* stmt);
void stmt_dump(Stmt* stmt);
void stmts_free_all(Stmt** head);
void stmts_dump(Stmt** head);


// parent object
typedef struct Module {
    const char* name;           // module name, stored in string pool
    const char* filename;       // source file, stored in string pool
    Stmt* stmts;                // linked list of statements
} Module;

Module* module_new(const char* name, const char* filename);
void module_free(Module* module);
void module_dump(Module* mod);
