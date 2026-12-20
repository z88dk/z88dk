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

//-----------------------------------------------------------------------------
// Symbols
//-----------------------------------------------------------------------------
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

static Symbol* symbols_add_internal(Symbol** head,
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

    sym = xnew(Symbol);
    sym->name = spool_add(name);
    sym->type = type;
    sym->scope = scope;
    sym->filename = spool_add(filename);
    sym->line_num = line_num;
    sym->value = 0;
    sym->expr = NULL;
    HASH_ADD_STR(*head, name, sym);
    return sym;
}

Symbol* symbols_add(Symbol** head, const char* name,
                    ObjSymbolType type, ObjSymbolScope scope,
                    const char* filename, int line_num
                   ) {
    return symbols_add_internal(head, name, type, scope, filename, line_num, false);
}

Symbol* symbols_replace(Symbol** head, const char* name,
                        ObjSymbolType type, ObjSymbolScope scope,
                        const char* filename, int line_num
                       ) {
    return symbols_add_internal(head, name, type, scope, filename, line_num, true);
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
    symbols_free_all(&mod->symbols);
    xfree(mod);
}

void module_dump(Module* mod) {
    printf("Module: %s\n", mod->name);
    printf("    Source Filename: %s\n", mod->src_filename);
    printf("    Object Filename: %s\n", mod->obj_filename);
    sections_dump_all(&mod->sections);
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
// Driver
//-----------------------------------------------------------------------------
bool assemble_file(const char* src_filename, const char* obj_filename,
                   CpuType cpu_type, FloatType float_type,
                   ConstSymbol* const_symbols, FileEntry* includes,
                   Module** module_out
                  ) {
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
