//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "asm.h"
#include "const_symbols.h"
#include "cpu.h"
#include "float.h"
#include "options.h"
#include "parser.h"
#include "utils.h"
#include "utlist.h"
#include <stdio.h>
#include <string.h>

//-----------------------------------------------------------------------------
// Section
//-----------------------------------------------------------------------------

Section* section_new(const char* name) {
    Section* section = xnew(Section);
    section->name = spool_add(name);
    return section;
}

void section_free(Section* section) {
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
    xfree(mod);
}

void module_dump(Module* mod) {
    printf("Module: %s\n", mod->name);
    printf("    Source Filename: %s\n", mod->src_filename);
    printf("    Object Filename: %s\n", mod->obj_filename);
    sections_dump_all(&mod->sections);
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
