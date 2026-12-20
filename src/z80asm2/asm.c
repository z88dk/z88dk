//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "asm.h"
#include "const_symbols.h"
#include "cpu.h"
#include "float.h"
#include "model.h"
#include "options.h"
#include "parser.h"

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

bool assemble_file(const char* filename,
                   CpuType cpu_type, FloatType float_type,
                   ConstSymbol* const_symbols, FileEntry* includes,
                   Module** module_out
                  ) {
    // parse the source file into a module
    if (!parse_source_file(filename, cpu_type, float_type,
                           const_symbols, includes, module_out)) {
        module_free(*module_out);
        return false;
    }

    // compute all the constant expressions for BIT, IM, ...
    if (!compute_const_exprs(*module_out)) {
        module_free(*module_out);
        return false;
    }

    return true;
}
#endif
