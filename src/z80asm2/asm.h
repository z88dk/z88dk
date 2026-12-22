//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "const_symbols.h"
#include "cpu.h"
#include "expr.h"
#include "float.h"
#include "objfile.h"
#include "options.h"
#include "uthash.h"
#include <stdint.h>

typedef uint8_t byte_t;

//-----------------------------------------------------------------------------
typedef enum {
    SYMBOL_DECL_NONE,
    SYMBOL_DECL_EXTERN,
    SYMBOL_DECL_PUBLIC,
    SYMBOL_DECL_GLOBAL,
} SymbolDeclType;

const char* symbol_decl_type_to_string(SymbolDeclType decl_type);

//-----------------------------------------------------------------------------
typedef struct SymbolDecl {
    const char* name;               // symbol name, in string pool
    SymbolDeclType decl_type;       // declaration type
    const char* filename;           // source filename, in string pool
    int line_num;                   // source line number
    UT_hash_handle hh;              // makes this structure hashable
} SymbolDecl;

SymbolDecl* symbol_decl_new(const char* name, SymbolDeclType decl_type,
                            const char* filename, int line_num);
void symbol_decl_free(SymbolDecl* decl);
void symbol_decl_dump(SymbolDecl* decl);

void symbol_decls_free_all(SymbolDecl** head);
void symbol_decls_dump_all(SymbolDecl** head);

SymbolDecl* symbol_decls_lookup(SymbolDecl* const* head, const char* name);
SymbolDecl* symbol_decls_add(SymbolDecl** head, const char* name,
                             SymbolDeclType decl_type,
                             const char* filename, int line_num);
SymbolDecl* symbol_decls_replace(SymbolDecl** head, const char* name,
                                 SymbolDeclType decl_type,
                                 const char* filename, int line_num);

//-----------------------------------------------------------------------------
typedef struct Symbol {
    const char* name;               // symbol name, in string pool
    ObjSymbolType type;             // symbol type
    ObjSymbolScope scope;           // symbol scope
    bool used;                      // symbol used in expressions
    int value;                      // symbol value
    Expr* expr;                     // expression for computed symbols
    const char* filename;           // source filename, in string pool
    int line_num;                   // source line number
    UT_hash_handle hh;              // makes this structure hashable
} Symbol;

Symbol* symbol_new(const char* name, ObjSymbolType type, ObjSymbolScope scope,
                   const char* filename, int line_num);
void symbol_free(Symbol* sym);
void symbol_dump(const Symbol* sym);

void symbols_free_all(Symbol** head);
void symbols_dump_all(Symbol** head);

Symbol* symbols_lookup(Symbol* const* head, const char* name);
Symbol* symbols_add(Symbol** head, const char* name,
                    ObjSymbolType type, ObjSymbolScope scope,
                    const char* filename, int line_num);
Symbol* symbols_replace(Symbol** head, const char* name,
                        ObjSymbolType type, ObjSymbolScope scope,
                        const char* filename, int line_num);

//-----------------------------------------------------------------------------
typedef struct Patch {
    ObjRangeType range;             // range type of the patch
    Expr* expr;                     // expression to evaluate for the patch value
    int offset;                     // offset to start of section data
    struct Patch* next, * prev;     // linked list of patches
} Patch;

Patch* patch_new(ObjRangeType range, Expr* expr, int offset);
void patch_free(Patch* patch);
void patch_dump(Patch* patch);

void patches_free_all(Patch** head);
void patches_dump_all(Patch** head);

//-----------------------------------------------------------------------------
typedef struct Instr {
    int offset;                     // offset to start of section data
    byte_t* data;                   // bytes of this instruction
    int size;                       // size of this instruction in bytes
    Patch* patches;                 // linked list of patches
    // weak reference to symbol in module's symbols
    Symbol* label;                  // label for this instruction, if any,
    const char* filename;           // source filename, in string pool
    int line_num;                   // source line number
    struct Instr* next, * prev;     // linked list of instructions
} Instr;

Instr* instr_new(int offset, const byte_t* data, int size,
                 const char* filename, int line_num);
void instr_free(Instr* instr);
void instr_dump(Instr* instr);

void instrs_free_all(Instr** head);
void instrs_dump_all(Instr** head);

//-----------------------------------------------------------------------------
typedef struct Section {
    const char* name;               // section name, in string pool
    Instr* instrs;                  // linked list of instructions in this section
    struct Section* next, * prev;   // linked list of sections
} Section;

Section* section_new(const char* name);
void section_free(Section* section);
void section_dump(Section* section);

void sections_free_all(Section** head);
void sections_dump_all(Section** head);

//-----------------------------------------------------------------------------
typedef struct Module {
    const char* name;               // module name, in string pool
    const char* src_filename;       // source file, in string pool
    const char* obj_filename;       // object file, in string pool
    Section* sections;              // linked list of sections
    Section* cur_section;           // current section
    SymbolDecl* symbol_decls;       // hash table of symbol declarations
    Symbol* symbols;                // hash table of symbols
} Module;

Module* module_new(const char* name,
                   const char* src_filename, const char* obj_filename);
void module_free(Module* mod);
void module_dump(Module* mod);
Section* module_get_section(Module* mod, const char* name);

//-----------------------------------------------------------------------------
bool assemble_file(const char* src_filename, const char* obj_filename,
                   CpuType cpu_type, FloatType float_type,
                   ConstSymbol* const_symbols,
                   FileEntry* includes,
                   Module** module_out);
