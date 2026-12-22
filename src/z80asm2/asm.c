//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "asm.h"
#include "const_symbols.h"
#include "cpu.h"
#include "errors.h"
#include "expr.h"
#include "float.h"
#include "objfile.h"
#include "options.h"
#include "parser.h"
#include "utils.h"
#include "utlist.h"
#include <stdio.h>
#include <string.h>

const char* symbol_decl_type_to_string(SymbolDeclType decl_type) {
    static const char* decl_type_strings[] = {
        [SYMBOL_DECL_NONE] = "NONE",
        [SYMBOL_DECL_EXTERN] = "EXTERN",
        [SYMBOL_DECL_PUBLIC] = "PUBLIC",
        [SYMBOL_DECL_GLOBAL] = "GLOBAL"
    };

    return decl_type >= 0 &&
           (size_t)decl_type < sizeof(decl_type_strings) / sizeof(decl_type_strings[0]) ?
           decl_type_strings[decl_type] : "UNKNOWN";
}

//-----------------------------------------------------------------------------
// Symbol declarations
//-----------------------------------------------------------------------------
SymbolDecl* symbol_decl_new(const char* name, SymbolDeclType decl_type,
                            const char* filename, int line_num
                           ) {
    SymbolDecl* decl = xnew(SymbolDecl);
    decl->name = spool_add(name);
    decl->decl_type = decl_type;
    decl->filename = spool_add(filename);
    decl->line_num = line_num;
    return decl;
}

void symbol_decl_free(SymbolDecl* decl) {
    xfree(decl);
}

void symbol_decl_dump(SymbolDecl* decl) {
    printf("    SymbolDecl: name=\"%s\", decl_type=%s, file=%s:%d\n",
           decl->name,
           symbol_decl_type_to_string(decl->decl_type),
           decl->filename,
           decl->line_num);
}

void symbol_decls_free_all(SymbolDecl** head) {
    SymbolDecl* decl, * tmp;
    HASH_ITER(hh, *head, decl, tmp) {
        HASH_DEL(*head, decl);
        symbol_decl_free(decl);
    }
}

void symbol_decls_dump_all(SymbolDecl** head) {
    SymbolDecl* decl, * tmp;
    HASH_ITER(hh, *head, decl, tmp) {
        symbol_decl_dump(decl);
    }
}

SymbolDecl* symbol_decls_lookup(SymbolDecl* const* head, const char* name) {
    SymbolDecl* decl;
    HASH_FIND_STR(*head, name, decl);
    return decl;
}

static SymbolDecl* symbol_decls_add_impl(SymbolDecl** head,
        const char* name,
        SymbolDeclType decl_type,
        const char* filename, int line_num, bool replace
                                        ) {
    SymbolDecl* decl;
    HASH_FIND_STR(*head, name, decl);  // decl: output pointer

    if (decl != NULL) {
        if (replace) {
            decl->decl_type = decl_type;
            decl->filename = spool_add(filename);
            decl->line_num = line_num;
        }
        else if (decl->decl_type == decl_type) {
            // same declaration type, ignore
        }
        else {
            error_at_filename(filename, line_num,
                              "Symbol '%s' already declared at %s:%d",
                              name, decl->filename, decl->line_num);
        }
        return decl;
    }

    decl = symbol_decl_new(name, decl_type, filename, line_num);
    HASH_ADD_STR(*head, name, decl);
    return decl;
}

SymbolDecl* symbol_decls_add(SymbolDecl** head, const char* name,
                             SymbolDeclType decl_type, const char* filename, int line_num
                            ) {
    return symbol_decls_add_impl(head, name, decl_type,
                                 filename, line_num, false);
}

SymbolDecl* symbol_decls_replace(SymbolDecl** head, const char* name,
                                 SymbolDeclType decl_type, const char* filename, int line_num
                                ) {
    return symbol_decls_add_impl(head, name, decl_type,
                                 filename, line_num, true);
}

//-----------------------------------------------------------------------------
// Symbols
//-----------------------------------------------------------------------------
Symbol* symbol_new(const char* name, ObjSymbolType type, ObjSymbolScope scope,
                   const char* filename, int line_num
                  ) {
    Symbol* sym = xnew(Symbol);
    sym->name = spool_add(name);
    sym->type = type;
    sym->scope = scope;
    sym->filename = spool_add(filename);
    sym->line_num = line_num;
    sym->value = 0;
    sym->expr = NULL;
    return sym;
}

void symbol_free(Symbol* sym) {
    if (sym->expr) {
        expr_free(sym->expr);
    }
    xfree(sym);
}

void symbol_dump(const Symbol* sym) {
    printf("    Symbol: name=\"%s\", type=%s, scope=%s, value=%d, expr=",
           sym->name,
           obj_symbol_type_to_string(sym->type),
           obj_symbol_scope_to_string(sym->scope),
           sym->value);
    expr_dump(sym->expr);
    printf(", file=%s:%d\n",
           sym->filename,
           sym->line_num);
}

void symbols_free_all(Symbol** head) {
    Symbol* sym, * tmp;
    HASH_ITER(hh, *head, sym, tmp) {
        HASH_DEL(*head, sym);
        symbol_free(sym);
    }
}

void symbols_dump_all(Symbol** head) {
    Symbol* sym, * tmp;
    HASH_ITER(hh, *head, sym, tmp) {
        symbol_dump(sym);
    }
}

Symbol* symbols_lookup(Symbol* const* head, const char* name) {
    Symbol* sym;
    HASH_FIND_STR(*head, name, sym);
    return sym;
}

static Symbol* symbols_add_impl(Symbol** head,
                                const char* name,
                                ObjSymbolType type, ObjSymbolScope scope,
                                const char* filename, int line_num,
                                bool replace
                               ) {
    Symbol* sym;
    HASH_FIND_STR(*head, name, sym);  // sym: output pointer

    if (sym != NULL) {
        if (replace) {
            sym->type = type;
            sym->scope = scope;
            sym->filename = spool_add(filename);
            sym->line_num = line_num;
            sym->value = 0;
            if (sym->expr != NULL) {
                expr_free(sym->expr);
                sym->expr = NULL;
            }
        }
        else {
            error_at_filename(filename, line_num,
                              "Symbol '%s' already defined at %s:%d",
                              name, sym->filename, sym->line_num);
        }
        return sym;
    }

    sym = symbol_new(name, type, scope, filename, line_num);
    HASH_ADD_STR(*head, name, sym);
    return sym;
}

Symbol* symbols_add(Symbol** head, const char* name,
                    ObjSymbolType type, ObjSymbolScope scope,
                    const char* filename, int line_num
                   ) {
    return symbols_add_impl(head, name, type, scope, filename, line_num, false);
}

Symbol* symbols_replace(Symbol** head, const char* name,
                        ObjSymbolType type, ObjSymbolScope scope,
                        const char* filename, int line_num
                       ) {
    return symbols_add_impl(head, name, type, scope, filename, line_num, true);
}

//-----------------------------------------------------------------------------
// Patch
//-----------------------------------------------------------------------------
Patch* patch_new(ObjRangeType range, Expr* expr, int offset) {
    Patch* patch = xnew(Patch);
    patch->range = range;
    patch->expr = expr;         // take ownership of the expression
    patch->offset = offset;
    return patch;
}

void patch_free(Patch* patch) {
    expr_free(patch->expr);
    xfree(patch);
}

void patches_free_all(Patch** head) {
    Patch* patch, * tmp;
    DL_FOREACH_SAFE(*head, patch, tmp) {
        DL_DELETE(*head, patch);
        patch_free(patch);
    }
}

void patch_dump(Patch* patch) {
    printf("    Patch: range=%s, ", obj_range_type_to_string(patch->range));
    printf("expr=");
    expr_dump(patch->expr);
    printf(", offset=%d\n", patch->offset);
}

void patches_dump_all(Patch** head) {
    Patch* patch;
    DL_FOREACH(*head, patch) {
        patch_dump(patch);
    }
}

//-----------------------------------------------------------------------------
// Instruction
//-----------------------------------------------------------------------------
Instr* instr_new(int offset, const byte_t* data, int size,
                 const char* filename, int line_num
                ) {
    Instr* instr = xnew(Instr);
    instr->offset = offset;
    instr->data = xmalloc(size);
    memcpy(instr->data, data, size);
    instr->size = size;
    instr->filename = spool_add(filename);
    instr->line_num = line_num;
    return instr;
}

void instr_free(Instr* instr) {
    xfree(instr->data);
    patches_free_all(&instr->patches);
    xfree(instr);
}

void instr_dump(Instr* instr) {
    printf("    Instr: offset=%d, size=%d, bytes=", instr->offset, instr->size);
    for (int i = 0; i < instr->size; i++) {
        if (i > 0) {
            printf(" ");
        }
        printf("%02x", instr->data[i]);
    }
    printf(", label=%s", instr->label ? instr->label->name : "NULL");
    printf(", file=%s:%d\n", instr->filename, instr->line_num);
    patches_dump_all(&instr->patches);
}

void instrs_free_all(Instr** head) {
    Instr* instr, * tmp;
    DL_FOREACH_SAFE(*head, instr, tmp) {
        DL_DELETE(*head, instr);
        instr_free(instr);
    }
}

void instrs_dump_all(Instr** head) {
    Instr* instr;
    DL_FOREACH(*head, instr) {
        instr_dump(instr);
    }
}

//-----------------------------------------------------------------------------
// Section
//-----------------------------------------------------------------------------
Section* section_new(const char* name) {
    Section* section = xnew(Section);
    section->name = spool_add(name);
    return section;
}

void section_free(Section* section) {
    instrs_free_all(&section->instrs);
    xfree(section);
}

void sections_free_all(Section** head) {
    Section* section, * tmp;
    DL_FOREACH_SAFE(*head, section, tmp) {
        DL_DELETE(*head, section);
        section_free(section);
    }
}

void sections_dump_all(Section** head) {
    Section* section;
    DL_FOREACH(*head, section) {
        section_dump(section);
    }
}

void section_dump(Section* section) {
    printf("    Section: \"%s\"\n", section->name);
    instrs_dump_all(&section->instrs);
}

//-----------------------------------------------------------------------------
// Module
//-----------------------------------------------------------------------------
Module* module_new(const char* name,
                   const char* src_filename, const char* obj_filename
                  ) {
    Module* mod = xnew(Module);
    mod->name = spool_add(name);
    mod->src_filename = spool_add(src_filename);
    mod->obj_filename = spool_add(obj_filename);

    // create empty section
    module_get_section(mod, "");

    return mod;
}

void module_free(Module* mod) {
    sections_free_all(&mod->sections);
    symbol_decls_free_all(&mod->symbol_decls);
    symbols_free_all(&mod->symbols);
    xfree(mod);
}

void module_dump(Module* mod) {
    printf("Module: %s\n", mod->name);
    printf("    Source Filename: %s\n", mod->src_filename);
    printf("    Object Filename: %s\n", mod->obj_filename);
    sections_dump_all(&mod->sections);
    symbol_decls_dump_all(&mod->symbol_decls);
    symbols_dump_all(&mod->symbols);
}

Section* module_get_section(Module* mod, const char* name) {
    // find in list of sections
    Section* section = NULL;
    DL_FOREACH(mod->sections, section) {
        if (strcmp(section->name, name) == 0) {
            mod->cur_section = section;
            return section;
        }
    }

    // create new section
    section = section_new(name);
    DL_APPEND(mod->sections, section);
    mod->cur_section = section;
    return  section;
}

//-----------------------------------------------------------------------------
// Analyze Statements
//-----------------------------------------------------------------------------
static bool resolve_local_labels(Module* mod, Stmt* stmts) {
    (void)mod;
    int start_errors = g_errors.count;

    // empty string before first label
    const char* last_label = spool_add("");

    Stmt* stmt;
    DL_FOREACH(stmts, stmt) {
        switch (stmt->type) {
        case STMT_LABEL: {
            // check if local label
            const char* at_pos = strchr(stmt->stmt.label, '@');

            // no '@', so it's a global label
            if (at_pos == NULL) {
                last_label = stmt->stmt.label;  // update last label
            }
            // first label is local, error
            else if (last_label[0] == '\0') {
                error_at_filename(stmt->filename, stmt->line_num,
                                  "Local label '%s' defined before any global label",
                                  stmt->stmt.label);
            }
            // label does not start with '@', error
            else if (at_pos != stmt->stmt.label) {
                error_at_filename(stmt->filename, stmt->line_num,
                                  "Fully qualified local label '%s' not allowed",
                                  stmt->stmt.label);
            }
            // replace local label with last label
            else {
                const char* full_label = spool_printf("%s%s",
                                                      last_label, stmt->stmt.label);
                stmt->stmt.label = full_label;
            }
            break;
        }

        case STMT_DIRECTIVE: {
            Directive* dir = stmt->stmt.dir;

            // qualify local labels in directive expressions
            Expr* expr;
            DL_FOREACH(dir->exprs, expr) {
                ExprNode* node;
                DL_FOREACH(expr->rpn, node) {
                    if (node->op == OP_IDENT) {
                        if (node->value.symbol_name[0] == '@') {
                            // qualify local label with last label
                            const char* full_label = spool_printf("%s%s",
                                                                  last_label, node->value.symbol_name);
                            node->value.symbol_name = full_label;
                        }
                    }
                }
            }

            DefBytes* db;
            DL_FOREACH(dir->def_bytes, db) {
                if (db->expr) {
                    ExprNode* node;
                    DL_FOREACH(db->expr->rpn, node) {
                        if (node->op == OP_IDENT) {
                            if (node->value.symbol_name[0] == '@') {
                                // qualify local label with last label
                                const char* full_label = spool_printf("%s%s",
                                                                      last_label, node->value.symbol_name);
                                node->value.symbol_name = full_label;
                            }
                        }
                    }
                }
            }

            DefgroupEntry* defgroup;
            DL_FOREACH(dir->defgroup, defgroup) {
                if (defgroup->expr) {
                    ExprNode* node;
                    DL_FOREACH(defgroup->expr->rpn, node) {
                        if (node->op == OP_IDENT) {
                            if (node->value.symbol_name[0] == '@') {
                                // qualify local label with last label
                                const char* full_label = spool_printf("%s%s",
                                                                      last_label, node->value.symbol_name);
                                node->value.symbol_name = full_label;
                            }
                        }
                    }
                }
            }

            DefvarsEntry* defvars;
            DL_FOREACH(dir->defvars, defvars) {
                if (defvars->count_expr) {
                    ExprNode* node;
                    DL_FOREACH(defvars->count_expr->rpn, node) {
                        if (node->op == OP_IDENT) {
                            if (node->value.symbol_name[0] == '@') {
                                // qualify local label with last label
                                const char* full_label = spool_printf("%s%s",
                                                                      last_label, node->value.symbol_name);
                                node->value.symbol_name = full_label;
                            }
                        }
                    }
                }
            }
            break;
        }

        case STMT_OPCODE: {
            Opcode* opc = stmt->stmt.opc;
            for (int i = 0; i < opc->num_operands; i++) {
                Operand* operand = &opc->operands[i];
                if (operand->expr != NULL) {
                    ExprNode* node;
                    DL_FOREACH(operand->expr->rpn, node) {
                        if (node->op == OP_IDENT) {
                            if (node->value.symbol_name[0] == '@') {
                                // qualify local label with last label
                                const char* full_label = spool_printf("%s%s",
                                                                      last_label, node->value.symbol_name);
                                node->value.symbol_name = full_label;
                            }
                        }
                    }
                }
            }
            break;
        }

        default:
            xassert(false);  // unknown statement type
        }
    }

    return g_errors.count == start_errors;
}

static bool collect_defined_symbols(Stmt* stmts, SymbolDecl** out_symbols) {
    int start_errors = g_errors.count;
    Stmt* stmt;
    *out_symbols = NULL;
    DL_FOREACH(stmts, stmt) {
        switch (stmt->type) {
        case STMT_LABEL: {
            const char* label = stmt->stmt.label;
            SymbolDecl* decl = symbol_decls_lookup(out_symbols, label);
            if (decl != NULL) {
                error_at_filename(stmt->filename, stmt->line_num,
                                  "Symbol '%s' already defined at %s:%d",
                                  label, decl->filename, decl->line_num);
            }
            else {
                symbol_decls_add(out_symbols,
                                 label,
                                 SYMBOL_DECL_PUBLIC,  // will not be used, just to mark as defined
                                 stmt->filename,
                                 stmt->line_num);
            }
            break;
        }

        case STMT_DIRECTIVE: {
            if (stmt->stmt.dir->directive == KW_DEFC) {
                xassert(stmt->stmt.dir->names != NULL);
                const char* name = stmt->stmt.dir->names->name;
                SymbolDecl* decl = symbol_decls_lookup(out_symbols, name);
                if (decl != NULL) {
                    error_at_filename(stmt->filename, stmt->line_num,
                                      "Symbol '%s' already defined at %s:%d",
                                      name, decl->filename, decl->line_num);
                }
                else {
                    symbol_decls_add(out_symbols,
                                     name,
                                     SYMBOL_DECL_PUBLIC,  // will not be used, just to mark as defined
                                     stmt->filename,
                                     stmt->line_num);
                }
            }
            break;
        }

        case STMT_OPCODE:
            // nothing to do
            break;

        default:
            xassert(0);
        }
    }
    return g_errors.count == start_errors;
}

static bool collect_declared_symbols(Stmt* stmts, Keyword directive,
                                     SymbolDecl** out_symbols
                                    ) {
    int start_errors = g_errors.count;
    Stmt* stmt;
    *out_symbols = NULL;
    DL_FOREACH(stmts, stmt) {
        if (stmt->type == STMT_DIRECTIVE) {
            Directive* dir = stmt->stmt.dir;
            if (dir->directive == directive) {
                NameEntry* entry;
                DL_FOREACH(dir->names, entry) {
                    SymbolDeclType decl_type =
                        dir->directive == KW_EXTERN ? SYMBOL_DECL_EXTERN :
                        dir->directive == KW_PUBLIC ? SYMBOL_DECL_PUBLIC :
                        SYMBOL_DECL_GLOBAL;  // KW_GLOBAL
                    symbol_decls_add(out_symbols,
                                     entry->name,
                                     decl_type,
                                     stmt->filename,
                                     stmt->line_num);
                }
            }
        }
    }
    return g_errors.count == start_errors;
}

static bool collect_symbol_decls(Module* mod, Stmt* stmts) {
    int start_errors = g_errors.count;

    // collect all defined symbols, to determine if GLOBAL are PUBLIC or EXTERN
    SymbolDecl* defined_symbols = NULL;
    if (!collect_defined_symbols(stmts, &defined_symbols)) {
        symbol_decls_free_all(&defined_symbols);
        return false;
    }

    // collect all declared symbols (EXTERN, PUBLIC, GLOBAL)
    SymbolDecl* extern_symbols = NULL;
    if (!collect_declared_symbols(stmts, KW_EXTERN, &extern_symbols)) {
        symbol_decls_free_all(&defined_symbols);
        symbol_decls_free_all(&extern_symbols);
        return false;
    }

    SymbolDecl* public_symbols = NULL;
    if (!collect_declared_symbols(stmts, KW_PUBLIC, &public_symbols)) {
        symbol_decls_free_all(&defined_symbols);
        symbol_decls_free_all(&extern_symbols);
        symbol_decls_free_all(&public_symbols);
        return false;
    }

    SymbolDecl* global_symbols = NULL;
    if (!collect_declared_symbols(stmts, KW_GLOBAL, &global_symbols)) {
        symbol_decls_free_all(&defined_symbols);
        symbol_decls_free_all(&extern_symbols);
        symbol_decls_free_all(&public_symbols);
        symbol_decls_free_all(&global_symbols);
        return false;
    }

    // GLOBAL symbols that are also defined are PUBLIC, otherwise they are EXTERN
    SymbolDecl* global_decl, * tmp;
    HASH_ITER(hh, global_symbols, global_decl, tmp) {
        SymbolDecl* defined_decl = symbol_decls_lookup(&defined_symbols,
                                   global_decl->name);
        if (defined_decl != NULL) {
            // GLOBAL symbol is also defined, so it's PUBLIC
            symbol_decls_add(&public_symbols,
                             global_decl->name,
                             SYMBOL_DECL_PUBLIC,
                             global_decl->filename,
                             global_decl->line_num);
        }
        else {
            // GLOBAL symbol is not defined, so it's EXTERN
            symbol_decls_add(&extern_symbols,
                             global_decl->name,
                             SYMBOL_DECL_EXTERN,
                             global_decl->filename,
                             global_decl->line_num);
        }
    }
    symbol_decls_free_all(&global_symbols);

    // EXTERN symbols that are defined are ignored, otherwise they are added
    // to the module's symbol declarations
    SymbolDecl* extern_decl;
    HASH_ITER(hh, extern_symbols, extern_decl, tmp) {
        SymbolDecl* defined_decl = symbol_decls_lookup(&defined_symbols,
                                   extern_decl->name);
        if (defined_decl == NULL) {
            // EXTERN symbol is not defined, so add it to the module's symbol declarations
            symbol_decls_add(&mod->symbol_decls,
                             extern_decl->name,
                             SYMBOL_DECL_EXTERN,
                             extern_decl->filename,
                             extern_decl->line_num);
        }
    }
    symbol_decls_free_all(&extern_symbols);

    // PUBLIC symbols that are defined are added to the module's symbol
    // declarations, not defined is an error
    SymbolDecl* public_decl;
    HASH_ITER(hh, public_symbols, public_decl, tmp) {
        SymbolDecl* defined_decl = symbol_decls_lookup(&defined_symbols,
                                   public_decl->name);
        if (defined_decl != NULL) {
            // PUBLIC symbol is defined, so add it to the module's symbol declarations
            symbol_decls_add(&mod->symbol_decls,
                             public_decl->name,
                             SYMBOL_DECL_PUBLIC,
                             public_decl->filename,
                             public_decl->line_num);
        }
        else {
            // PUBLIC symbol is not defined, so it's an error
            error_at_filename(public_decl->filename, public_decl->line_num,
                              "PUBLIC symbol '%s' is not defined",
                              public_decl->name);
        }
    }
    symbol_decls_free_all(&public_symbols);
    symbol_decls_free_all(&defined_symbols);

    return g_errors.count == start_errors;
}

static bool assemble_label(Module* mod, const char* label,
                           const char* filename, int line_num
                          ) {
    // check if symbol already exists
    Symbol* sym = symbols_lookup(&mod->symbols, label);
    if (sym != NULL) {
        error_at_filename(filename, line_num,
                          "Symbol '%s' already defined at %s:%d",
                          label, sym->filename, sym->line_num);
        return false;
    }

    // check if declared PUBLIC
    SymbolDecl* decl = symbol_decls_lookup(&mod->symbol_decls, label);
    ObjSymbolScope scope = SCOPE_LOCAL;
    if (decl != NULL && decl->decl_type == SYMBOL_DECL_PUBLIC) {
        scope = SCOPE_PUBLIC;
    }

    // compute offset of label in current section
    int offset = 0;
    if (mod->cur_section->instrs) {
        Instr* last_instr = mod->cur_section->instrs->prev;
        offset = last_instr->offset + last_instr->size;
    }

    // add symbol to module's symbols
    Symbol* symbol = symbols_add(&mod->symbols, label,
                                 TYPE_ADDRESS, scope,
                                 filename, line_num);
    symbol->value = offset;

    // add instruction with label to current section
    Instr* instr = instr_new(offset, NULL, 0, filename, line_num);
    instr->label = symbol;

    DL_APPEND(mod->cur_section->instrs, instr);

    return true;
}

static bool assemble_directive(Module* mod, Directive* dir,
                               const char* filename, int line_num
                              ) {
    (void)mod;
    (void)dir;
    (void)filename;
    (void)line_num;
    /*
    switch (dir->directive) {
    case KW_DEFC:
        return assemble_defc(mod, dir, filename, line_num);
    case KW_DEFB:
        return assemble_defb(mod, dir, filename, line_num);
    case KW_DEFW:
        return assemble_defw(mod, dir, filename, line_num);
    case KW_DEFQ:
        return assemble_defq(mod, dir, filename, line_num);
    case KW_DEFS:
        return assemble_defs(mod, dir, filename, line_num);
    case KW_DEFGROUP:
        return assemble_defgroup(mod, dir, filename, line_num);
    case KW_DEFVARS:
        return assemble_defvars(mod, dir, filename, line_num);
    default:
        error_at_filename(filename, line_num,
            "Directive '%s' not implemented",
            keyword_to_string(dir->directive));
        return false;
    }
    */
    return false;
}

static bool assemble_opcode(Module* mod, Opcode* opc,
                            const char* filename, int line_num
                           ) {
    (void)mod;
    (void)opc;
    (void)filename;
    (void)line_num;
    /*
    switch (opc->opcode) {
    case KW_NOP:
        return assemble_nop(mod, opc, filename, line_num);
    case KW_LD:
        return assemble_ld(mod, opc, filename, line_num);
    case KW_INC:
        return assemble_inc(mod, opc, filename, line_num);
    case KW_DEC:
        return assemble_dec(mod, opc, filename, line_num);
    case KW_JP:
        return assemble_jp(mod, opc, filename, line_num);
    case KW_JR:
        return assemble_jr(mod, opc, filename, line_num);
    case KW_CALL:
        return assemble_call(mod, opc, filename, line_num);
    case KW_RET:
        return assemble_ret(mod, opc, filename, line_num);
    default:
        error_at_filename(filename, line_num,
            "Opcode '%s' not implemented",
            keyword_to_string(opc->opcode));
        return false;
    }
    */
    return false;
}

static bool assemble_module(Module* mod, Stmt* stmts) {
    int start_errors = g_errors.count;
    Stmt* stmt;
    DL_FOREACH(stmts, stmt) {
        switch (stmt->type) {
        case STMT_LABEL:
            // ignore return to parse whole file
            (void)assemble_label(mod, stmt->stmt.label,
                                 stmt->filename, stmt->line_num);
            break;
        case STMT_DIRECTIVE:
            // ignore return to parse whole file
            (void)assemble_directive(mod, stmt->stmt.dir,
                                     stmt->filename, stmt->line_num);
            break;
        case STMT_OPCODE:
            // ignore return to parse whole file
            (void)assemble_opcode(mod, stmt->stmt.opc,
                                  stmt->filename, stmt->line_num);
            break;
        default:
            xassert(0);
        }
    }
    return g_errors.count == start_errors;
}

static bool analyze_statements(Module* mod, Stmt* stmts) {
    if (!resolve_local_labels(mod, stmts)) {
        return false;
    }
    if (!collect_symbol_decls(mod, stmts)) {
        return false;
    }
    if (!assemble_module(mod, stmts)) {
        return false;
    }
    return true;
}

//-----------------------------------------------------------------------------
// Driver
//-----------------------------------------------------------------------------
bool assemble_file(const char* src_filename, const char* obj_filename,
                   CpuType cpu_type, FloatType float_type,
                   ConstSymbol* const_symbols, FileEntry* includes,
                   Module** module_out) {
    if (g_options.verbose) {
        printf("Assemble %s to %s\n", src_filename, obj_filename);
    }

    // parse the source file
    Stmt* stmts = NULL;
    if (!parse_source_file(src_filename,
                           cpu_type, float_type,
                           const_symbols, includes,
                           &stmts)) {
        stmts_free_all(&stmts);
        return false;
    }

    // create the module and analyze the statements
    const char* mod_name = file_basename(src_filename);
    Module* mod = module_new(mod_name, src_filename, obj_filename);

    if (!analyze_statements(mod, stmts)) {
        stmts_free_all(&stmts);
        module_free(mod);
        return false;
    }

    stmts_free_all(&stmts);
    *module_out = mod;
    return true;
}

#if 0
static bool compute_const_exprs(Module* mod) {
    Stmt* stmt;
    DL_FOREACH(mod->stmts, stmt) {
        if (stmt->type == STMT_OPCODE) {
            Opcode* opc = stmt->stmt.opcode;
            if (opc->opcode == KW_BIT || opc->opcode == KW_RES || opc->opcode == KW_SET ||
                    opc->opcode == KW_IM || opc->opcode == KW_RST
               ) {
                xassert(opc->num_operands >= 1);
                xassert(opc->operands[0].expr != NULL);
                int value;
                if (!expr_eval(opc->operands[0].expr, &value)) {
                    error_at_token(stmt->token,
                                   "Cannot evaluate constant expression");
                    return false;
                }
                if (opc->num_operands != 2) {
                    error_at_token(stmt->token,
                                   "Expected 2 operands for %s instruction",
                                   keyword_to_string(opc->opcode));
                    return false;
                }
            }
            else if (opc->opcode == KW_RR || opc->opcode == KW_RL ||
                     opc->opcode == KW_AND || opc->opcode == KW_OR ||
                     opc->opcode == KW_XOR) {
                if (opc->num_operands != 1) {
                    error_at_token(stmt->token,
                                   "Expected 1 operand for %s instruction",
                                   keyword_to_string(opc->opcode));
                    return false;
                }
            }
            else {
                continue; // skip other opcodes
            }
            for (int i = 0; i < opc->num_operands; i++) {
                Operand* operand = &opc->operands[i];
                if (operand->expr) {

                }
            }
        }
    }
    return true;
}

#endif

