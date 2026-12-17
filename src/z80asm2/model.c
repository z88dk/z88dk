//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "expr.h"
#include "model.h"
#include "utils.h"
#include "utlist.h"

//-----------------------------------------------------------------------------

NameEntry* name_entry_new(const char* name) {
    NameEntry* entry = xnew(NameEntry);
    entry->name = spool_add(name);
    return entry;
}

void name_entry_free(NameEntry* entry) {
    xfree(entry);
}

void name_entry_free_all(NameEntry** head) {
    NameEntry* entry, * tmp;
    DL_FOREACH_SAFE(*head, entry, tmp) {
        DL_DELETE(*head, entry);
        name_entry_free(entry);
    }
}

//-----------------------------------------------------------------------------

FloatEntry* float_entry_new(double value) {
    FloatEntry* entry = xnew(FloatEntry);
    entry->value = value;
    return entry;
}

void float_entry_free(FloatEntry* entry) {
    xfree(entry);
}

void float_entry_free_all(FloatEntry** head) {
    FloatEntry* entry, * tmp;
    DL_FOREACH_SAFE(*head, entry, tmp) {
        DL_DELETE(*head, entry);
        float_entry_free(entry);
    }
}

//-----------------------------------------------------------------------------

DefgroupEntry* defgroup_entry_new(const char* name) {
    DefgroupEntry* entry = xnew(DefgroupEntry);
    entry->name = spool_add(name);
    entry->expr = NULL;
    return entry;
}

void defgroup_entry_free(DefgroupEntry* entry) {
    if (entry->expr) {
        expr_free(entry->expr);
    }
    xfree(entry);
}

void defgroup_entry_free_all(DefgroupEntry** head) {
    DefgroupEntry* entry, * tmp;
    DL_FOREACH_SAFE(*head, entry, tmp) {
        DL_DELETE(*head, entry);
        defgroup_entry_free(entry);
    }
}

//-----------------------------------------------------------------------------

DefvarsEntry* defvars_entry_new(const char* name, DefvarsType type) {
    DefvarsEntry* entry = xnew(DefvarsEntry);
    entry->name = name ? spool_add(name) : NULL;
    entry->type = type;
    return entry;
}

void defvars_entry_free(DefvarsEntry* entry) {
    if (entry->count_expr) {
        expr_free(entry->count_expr);
    }
    xfree(entry);
}

void defvars_entry_free_all(DefvarsEntry** head) {
    DefvarsEntry* entry, * tmp;
    DL_FOREACH_SAFE(*head, entry, tmp) {
        DL_DELETE(*head, entry);
        defvars_entry_free(entry);
    }
}

//-----------------------------------------------------------------------------

DefBytes* def_bytes_new(void) {
    DefBytes* db = xnew(DefBytes);
    return db;
}

void def_bytes_free(DefBytes* db) {
    if (db->expr) {
        expr_free(db->expr);
    }
    xfree(db);
}

void def_bytes_free_all(DefBytes** head) {
    DefBytes* db, * tmp;
    DL_FOREACH_SAFE(*head, db, tmp) {
        DL_DELETE(*head, db);
        def_bytes_free(db);
    }
}

//-----------------------------------------------------------------------------

Directive* directive_new(Keyword directive) {
    Directive* dir = xnew(Directive);
    dir->directive = directive;
    return dir;
}

void directive_free(Directive* directive) {
    name_entry_free_all(&directive->names);
    expr_free_all(&directive->exprs);
    def_bytes_free_all(&directive->def_bytes);
    defgroup_entry_free_all(&directive->defgroup);
    defvars_entry_free_all(&directive->defvars);
    float_entry_free_all(&directive->floats);
    xfree(directive);
}

//-----------------------------------------------------------------------------

Opcode* opcode_new(Keyword opcode) {
    Opcode* opc = xnew(Opcode);
    opc->opcode = opcode;
    return opc;
}

void opcode_free(Opcode* opcode) {
    for (int i = 0; i < MAX_ASM_OPERANDS; i++) {
        if (opcode->operands[i].expr) {
            expr_free(opcode->operands[i].expr);
        }
    }
    xfree(opcode);
}

Stmt* stmt_new(StmtType type, const char* filename, int line_num) {
    Stmt* stmt = xnew(Stmt);
    stmt->type = type;
    stmt->filename = spool_add(filename);
    stmt->line_num = line_num;
    switch (stmt->type) {
    case STMT_DIRECTIVE:
        stmt->stmt.dir = directive_new(KW_NONE);
        break;
    case STMT_OPCODE:
        stmt->stmt.opc = opcode_new(KW_NONE);
        break;
    case STMT_LABEL:
        // no resources to free for label
        break;
    default:
        xassert(0);
    }
    return stmt;
}

void stmt_free(Stmt* stmt) {
    if (!stmt) {
        return;
    }
    switch (stmt->type) {
    case STMT_DIRECTIVE:
        directive_free(stmt->stmt.dir);
        break;
    case STMT_OPCODE:
        opcode_free(stmt->stmt.opc);
        break;
    case STMT_LABEL:
        // no resources to free for label
        break;
    default:
        xassert(0);
    }
    xfree(stmt);
}

void stmts_free_all(Stmt** head) {
    Stmt* stmt, * tmp;
    DL_FOREACH_SAFE(*head, stmt, tmp) {
        DL_DELETE(*head, stmt);
        stmt_free(stmt);
    }
}

static void expr_dump(const Expr* expr) {
    if (expr == NULL) {
        printf("<null>");
    }
    else if (expr->text != NULL) {
        printf("%s", utstring_body(expr->text));
    }
}

static void directive_dump(const Directive* dir) {
    printf("Directive %s", keyword_to_string(dir->directive));

    NameEntry* name;
    if (dir->names) {
        printf(" Names=");
        DL_FOREACH(dir->names, name) {
            if (name != dir->names) {
                printf(",");
            }
            printf("%s", name->name);
        }
    }

    Expr* expr;
    if (dir->exprs) {
        printf(" Exprs=");
        DL_FOREACH(dir->exprs, expr) {
            if (expr != dir->exprs) {
                printf(",");
            }
            expr_dump(expr);
        }
    }

    if (dir->str_value) {
        printf(" String=%s", format_c_string(dir->str_value));
    }

    DefBytes* byte;
    if (dir->def_bytes) {
        printf(" DefBytes=");
        DL_FOREACH(dir->def_bytes, byte) {
            if (byte != dir->def_bytes) {
                printf(",");
            }
            if (byte->expr) {
                expr_dump(byte->expr);
            }
            else {
                printf("%s", format_c_string(byte->str_value));
            }
        }
    }

    DefgroupEntry* defgroup;
    if (dir->defgroup) {
        printf(" Defgroup=");
        DL_FOREACH(dir->defgroup, defgroup) {
            if (defgroup != dir->defgroup) {
                printf(",");
            }
            printf("%s", defgroup->name);
            if (defgroup->expr) {
                printf("=");
                expr_dump(defgroup->expr);
            }
        }
    }

    DefvarsEntry* defvars;
    if (dir->defvars) {
        printf(" Defvars=");
        DL_FOREACH(dir->defvars, defvars) {
            if (defvars != dir->defvars) {
                printf(",");
            }
            if (defvars->name) {
                printf("%s", defvars->name);
            }
            if (!defvars->count_expr) {
                continue;
            }
            if (defvars->name) {
                printf(":");
            }
            switch (defvars->type) {
            case DS_BYTE:
                printf("byte");
                break;
            case DS_WORD:
                printf("word");
                break;
            case DS_PTR:
                printf("ptr");
                break;
            case DS_QUAD:
                printf("quad");
                break;
            }
            printf("*");
            expr_dump(defvars->count_expr);
        }
    }

    FloatEntry* float_entry;
    if (dir->floats) {
        printf(" Floats=");
        DL_FOREACH(dir->floats, float_entry) {
            if (float_entry != dir->floats) {
                printf(",");
            }
            printf("%g", float_entry->value);
        }
    }

    if (dir->directive == KW_MMU && dir->mmu_reg == KW_A) {
        printf(" Reg=%s", keyword_to_string(dir->mmu_reg));
    }
}

static void operand_dump(const Operand* operand) {
    switch (operand->type) {
    case OPERAND_NONE:
        break;
    case OPERAND_REG:
        printf("%s", keyword_to_string(operand->reg));
        break;
    case OPERAND_IMM:
        expr_dump(operand->expr);
        break;
    case OPERAND_MEM:
        printf("(");
        expr_dump(operand->expr);
        printf(")");
        break;
    case OPERAND_SEG_MEM:
        printf("(%s:", keyword_to_string(operand->reg));
        expr_dump(operand->expr);
        printf(")");
        break;
    case OPERAND_INDIRECT:
        printf("(");
        printf("%s%s", keyword_to_string(operand->reg),
               operand->post_increment == 1 ? "+" :
               operand->post_increment == -1 ? "-" : "");
        printf(")");
        break;
    case OPERAND_BASED:
        printf("%s+", keyword_to_string(operand->reg));
        expr_dump(operand->expr);
        break;
    case OPERAND_INDEXED:
        printf("(");
        printf("%s+", keyword_to_string(operand->reg));
        expr_dump(operand->expr);
        printf(")");
        break;
    case OPERAND_BIT_OP:
        printf("%s ", keyword_to_string(operand->opcode));
        expr_dump(operand->expr);
        break;
    case OPERAND_ROT_OP:
        printf("%s ", keyword_to_string(operand->opcode));
        printf("(");
        printf("%s+", keyword_to_string(operand->reg));
        expr_dump(operand->expr);
        printf(")");
        break;
    case OPERAND_AND_OP:
        printf("%s ", keyword_to_string(operand->opcode));
        printf("(%s)", keyword_to_string(operand->reg));
        break;
    default:
        xassert(0);
    }
}

static void opcode_dump(const Opcode* opc) {
    printf("Opcode");

    // show prefixes
    if (opc->num_prefixes > 0) {
        printf(" {");
        for (int i = 0; i < opc->num_prefixes; i++) {
            if (i > 0) {
                printf(" ");
            }
            printf("%s", keyword_to_string(opc->prefixes[i]));
        }
        printf("}");
    }

    // show opcode
    printf(" %s", keyword_to_string(opc->opcode));

    // show suffix
    if (opc->suffix != KW_NONE) {
        printf(".%s", keyword_to_string(opc->suffix));
    }

    printf(" ");

    // show flag
    if (opc->flag != KW_NONE) {
        printf("%s", keyword_to_string(opc->flag));
        if (opc->num_operands > 0) {
            printf(", ");
        }
    }

    for (int i = 0; i < opc->num_operands; i++) {
        if (i > 0) {
            printf(", ");
        }
        operand_dump(&opc->operands[i]);
    }
}

void stmt_dump(Stmt* stmt) {
    printf("    %s:%d: ", stmt->filename, stmt->line_num);
    switch (stmt->type) {
    case STMT_DIRECTIVE:
        directive_dump(stmt->stmt.dir);
        break;
    case STMT_OPCODE:
        opcode_dump(stmt->stmt.opc);
        break;
    case STMT_LABEL:
        printf("Label %s", stmt->stmt.label);
        break;
    default:
        printf("Unknown statement");
        break;
    }
    printf("\n");
}

void stmts_dump(Stmt** head) {
    if (*head) {
        printf("  Statements:\n");
        Stmt* stmt;
        DL_FOREACH(*head, stmt) {
            stmt_dump(stmt);
        }
    }
}

//-----------------------------------------------------------------------------

Module* module_new(const char* name, const char* filename) {
    Module* mod = xnew(Module);
    mod->name = spool_add(name);
    mod->filename = spool_add(filename);
    return mod;
}

void module_free(Module* module) {
    stmts_free_all(&module->stmts);
    xfree(module);
}

void module_dump(Module* mod) {
    printf("Module: %s\n", mod->name);
    printf("  Filename: %s\n", mod->filename);
    stmts_dump(&mod->stmts);
}
