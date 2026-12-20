//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "const_symbols.h"
#include "cpu.h"
#include "errors.h"
#include "float.h"
#include "lexer.h"
#include "options.h"
#include "parser.h"
#include "preproc.h"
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
        printf("Statements:\n");
        Stmt* stmt;
        DL_FOREACH(*head, stmt) {
            stmt_dump(stmt);
        }
    }
}

//-----------------------------------------------------------------------------
// Predicates
//-----------------------------------------------------------------------------
static bool at_eol(const Token* cursor) {
    return cursor == NULL || cursor->type == TK_EOL;
}

static const Token* skip_to_eol(const Token* cursor) {
    while (cursor && !at_eol(cursor)) {
        cursor = cursor->next;
    }
    return cursor;
}

static bool at_eos(const Token* cursor) {
    return at_eol(cursor) ||
           cursor->type == TK_COLON || cursor->type == TK_BACKSLASH;
}

static const Token* skip_to_eos(const Token* cursor) {
    while (cursor && !at_eos(cursor)) {
        cursor = cursor->next;
    }
    return cursor;
}

static const Token* check_eos(const Token* cursor) {
    if (!at_eos(cursor)) {
        error_at_token(cursor, "Cannot parse '%s'",
                       cursor ? cursor->text : "end of input");
    }
    return skip_to_eos(cursor);
}

static bool at_end_operand(const Token* p) {
    return !p || at_eos(p) || p->type == TK_COMMA;
}

static const Token* check_end_operand(const Token* cursor) {
    if (!at_end_operand(cursor)) {
        error_at_token(cursor, "Expected end of operand, found '%s'",
                       cursor ? cursor->text : "end of input");
        return skip_to_eos(cursor);
    }
    return cursor;
}

//-----------------------------------------------------------------------------
// Directives parser
//-----------------------------------------------------------------------------
static bool is_equ(const Token** cursor, const char** name) {
    const Token* p = *cursor;

    // name EQU expression
    if (p && p->type == TK_IDENT &&
            p->next && p->next->keyword == KW_EQU) {
        *name = p->value.str_value;
        *cursor = p->next->next; // skip label and EQU
        return true;
    }

    // name = expression
    if (p && p->type == TK_IDENT &&
            p->next && p->next->type == TK_EQUAL) {
        *name = p->value.str_value;
        *cursor = p->next->next; // skip label and =
        return true;
    }

    // name: EQU expression
    if (p && p->type == TK_IDENT &&
            p->next && p->next->type == TK_COLON &&
            p->next->next && p->next->next->keyword == KW_EQU) {
        *name = p->value.str_value;
        *cursor = p->next->next->next; // skip label, :, and EQU
        return true;
    }

    // name: = expression
    if (p && p->type == TK_IDENT &&
            p->next && p->next->type == TK_COLON &&
            p->next->next && p->next->next->type == TK_EQUAL) {
        *name = p->value.str_value;
        *cursor = p->next->next->next; // skip label, :, and =
        return true;
    }

    return false;
}

static bool parse_label_equ(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* p = *cursor;
    const char* name = NULL;
    if (!is_equ(&p, &name)) {
        return false; // not a label EQU expression
    }

    // p now points to the expression tokens
    if (at_eos(p)) {
        error_at_token(*cursor, "Expected expression after EQU");
        *cursor = skip_to_eos(p);
        return true;    // EQU but error
    }

    Expr* expr = expr_new();
    if (!expr_parse_tokens(expr, &p, false)) {
        // error already reported
        expr_free(expr);
        *cursor = skip_to_eos(p);
        return true;    // EQU but error
    }

    // create a directive statement for the label EQU
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = KW_DEFC;
    NameEntry* name_entry = name_entry_new(name);
    DL_APPEND(stmt->stmt.dir->names, name_entry);
    DL_APPEND(stmt->stmt.dir->exprs, expr);
    DL_APPEND(*stmts, stmt);

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
    return true;
}

static bool parse_label(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* p = *cursor;
    const char* label_name = NULL;

    // .label
    if (p && p->type == TK_DOT &&
            p->next && p->next->type == TK_IDENT) {
        label_name = p->next->value.str_value;
        p = p->next->next;
    }
    // label:
    else if (p && p->type == TK_IDENT &&
             p->next && p->next->type == TK_COLON) {
        label_name = p->value.str_value;
        p = p->next->next;
    }
    else {
        return false; // not a label
    }

    Stmt* stmt = stmt_new(STMT_LABEL,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.label = spool_add(label_name);
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_module(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;

    const Token* p = *cursor;
    // first token must be MODULE
    if (!p || p->keyword != KW_MODULE) {
        return false;   // not MODULE
    }
    p = p->next;

    // next token must be an identifier for the module name
    if (!p || p->type != TK_IDENT) {
        error_at_token(*cursor, "Expected identifier after MODULE");
        *cursor = skip_to_eos(p);
        return true;    // found MODULE but error
    }
    const char* module_name = p->value.str_value;
    p = p->next;

    // create a directive statement for the MODULE
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = KW_MODULE;
    NameEntry* name_entry = name_entry_new(module_name);
    DL_APPEND(stmt->stmt.dir->names, name_entry);
    DL_APPEND(*stmts, stmt);

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
    return true;
}

static bool parse_section(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;

    const Token* p = *cursor;
    // first token must be SECTION
    if (!p || p->keyword != KW_SECTION) {
        return false;   // not SECTION
    }
    p = p->next;

    // next token must be an identifier for the section name
    if (!p || p->type != TK_IDENT) {
        error_at_token(*cursor, "Expected identifier after SECTION");
        *cursor = skip_to_eos(p);
        return true;    // found SECTION but error
    }
    const char* section_name = p->value.str_value;
    p = p->next;

    // create a directive statement for the SECTION
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = KW_SECTION;
    NameEntry* name_entry = name_entry_new(section_name);
    DL_APPEND(stmt->stmt.dir->names, name_entry);
    DL_APPEND(*stmts, stmt);

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
    return true;
}

static bool parse_org(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* p = *cursor;

    // first token must be ORG
    if (!p || p->keyword != KW_ORG) {
        return false;   // not ORG
    }
    p = p->next;

    // next token must be an expression for the ORG address
    if (!p || at_eos(p)) {
        error_at_token(*cursor, "Expected expression after ORG");
        *cursor = skip_to_eos(p);
        return true;    // found ORG but error
    }

    Expr* expr = expr_new();
    if (!expr_parse_tokens(expr, &p, false)) {
        // error already reported
        expr_free(expr);
        *cursor = skip_to_eos(p);
        return true;    // found ORG but error
    }

    // create a directive statement for the ORG
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = KW_ORG;
    DL_APPEND(stmt->stmt.dir->exprs, expr);
    DL_APPEND(*stmts, stmt);

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
    return true;
}

static bool parse_align(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* p = *cursor;

    // first token must be ALIGN
    if (!p || p->keyword != KW_ALIGN) {
        return false;   // not ALIGN
    }
    p = p->next;

    // next token must be an expression for the ALIGN value
    if (!p || at_eos(p)) {
        error_at_token(*cursor, "Expected expression after ALIGN");
        *cursor = skip_to_eos(p);
        return true;    // found ALIGN but error
    }

    Expr* expr1 = expr_new();
    if (!expr_parse_tokens(expr1, &p, false)) {
        // error already reported
        expr_free(expr1);
        *cursor = skip_to_eos(p);
        return true;    // found ALIGN but error
    }

    // next can come an optional comma and a second expression for the fill value
    Expr* expr2 = NULL;
    if (p && p->type == TK_COMMA) {
        p = p->next;

        if (!p || at_eos(p)) {
            error_at_token(*cursor, "Expected expression after ',' in ALIGN");
            expr_free(expr1);
            *cursor = skip_to_eos(p);
            return true;    // found ALIGN but error
        }

        expr2 = expr_new();
        if (!expr_parse_tokens(expr2, &p, false)) {
            // error already reported
            expr_free(expr1);
            expr_free(expr2);
            *cursor = skip_to_eos(p);
            return true;    // found ALIGN but error
        }
    }

    // create a directive statement for the ALIGN
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = KW_ALIGN;
    DL_APPEND(stmt->stmt.dir->exprs, expr1);
    if (expr2) {
        DL_APPEND(stmt->stmt.dir->exprs, expr2);
    }
    DL_APPEND(*stmts, stmt);

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
    return true;
}

static bool parse_defs(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* start = *cursor;
    if (!(start && (start->keyword == KW_DEFS || start->keyword == KW_DS))) {
        return false;
    }
    const Token* p = start->next;
    if (at_eos(p)) {
        error_at_token(start, "Expected an expression after DEFS");
        *cursor = skip_to_eos(p);
        return true;
    }

    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = KW_DEFS;
    Expr* count = expr_new();
    DL_APPEND(stmt->stmt.dir->exprs, count);
    if (!expr_parse_tokens(count, &p, false)) {
        stmt_free(stmt);
        *cursor = skip_to_eos(p);
        return true;
    }

    if (p && p->type == TK_COMMA) {
        p = p->next;
        if (at_eos(p)) {
            error_at_token(start, "Expected an expression or string after ',' in DEFS");
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }
        if (p->type == TK_STR) {
            stmt->stmt.dir->str_value = p->value.str_value;
            p = p->next;
        }
        else {
            Expr* fill = expr_new();
            DL_APPEND(stmt->stmt.dir->exprs, fill);
            if (!expr_parse_tokens(fill, &p, false)) {
                stmt_free(stmt);
                *cursor = skip_to_eos(p);
                return true;
            }
        }
    }

    if (!at_eos(p)) {
        *cursor = check_eos(p);
        stmt_free(stmt);
        return true;
    }
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_defb(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* start = *cursor;
    if (!(start && (start->keyword == KW_DEFB || start->keyword == KW_DB ||
                    start->keyword == KW_DEFM || start->keyword == KW_BYTE))) {
        return false;
    }

    const Token* p = start->next;
    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = KW_DEFB;
    for (;;) {
        if (at_eos(p) || p->type == TK_COMMA) {
            error_at_token(p ? p : start, "Expected an expression or string in DEFB");
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }

        DefBytes* entry = def_bytes_new();
        DL_APPEND(stmt->stmt.dir->def_bytes, entry);
        if (p->type == TK_STR) {
            entry->str_value = p->value.str_value;
            p = p->next;
        }
        else {
            entry->expr = expr_new();
            if (!expr_parse_tokens(entry->expr, &p, false)) {
                stmt_free(stmt);
                *cursor = skip_to_eos(p);
                return true;
            }
        }

        if (p && p->type == TK_COMMA) {
            p = p->next;
        }
        else {
            break;
        }
    }

    if (!at_eos(p)) {
        *cursor = check_eos(p);
        stmt_free(stmt);
        return true;
    }
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_data_exprs(const Token** cursor, Stmt** stmts,
                             Keyword directive, const Keyword* synonyms,
                             size_t synonym_count) {
    const Token* start = *cursor;
    if (!start) {
        return false;
    }
    bool matches = start->keyword == directive;
    for (size_t i = 0; i < synonym_count && !matches; i++) {
        matches = start->keyword == synonyms[i];
    }
    if (!matches) {
        return false;
    }

    const Token* p = start->next;
    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = directive;
    for (;;) {
        if (at_eos(p) || p->type == TK_COMMA) {
            error_at_token(p ? p : start, "Expected an expression in %s",
                           keyword_to_string(directive));
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }

        Expr* expr = expr_new();
        DL_APPEND(stmt->stmt.dir->exprs, expr);
        if (!expr_parse_tokens(expr, &p, false)) {
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }
        if (p && p->type == TK_COMMA) {
            p = p->next;
        }
        else {
            break;
        }
    }

    if (!at_eos(p)) {
        *cursor = check_eos(p);
        stmt_free(stmt);
        return true;
    }
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_defw(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    static const Keyword synonyms[] = { KW_DW, KW_WORD };
    return parse_data_exprs(cursor, stmts, KW_DEFW, synonyms,
                            sizeof(synonyms) / sizeof(synonyms[0]));
}

static bool parse_defw_be(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    static const Keyword synonyms[] = { KW_DW_BE, KW_DEFDB, KW_DDB, KW_WORD_BE };
    return parse_data_exprs(cursor, stmts, KW_DEFW_BE, synonyms,
                            sizeof(synonyms) / sizeof(synonyms[0]));
}

static bool parse_defp(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    static const Keyword synonyms[] = { KW_DP, KW_PTR };
    return parse_data_exprs(cursor, stmts, KW_DEFP, synonyms,
                            sizeof(synonyms) / sizeof(synonyms[0]));
}

static bool parse_defq(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    static const Keyword synonyms[] = { KW_DQ, KW_DWORD };
    return parse_data_exprs(cursor, stmts, KW_DEFQ, synonyms,
                            sizeof(synonyms) / sizeof(synonyms[0]));
}

static bool parse_phase(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* p = *cursor;

    // first token must be PHASE
    if (!p || p->keyword != KW_PHASE) {
        return false;   // not PHASE
    }
    p = p->next;

    // next token must be an expression for the PHASE value
    if (!p || at_eos(p)) {
        error_at_token(*cursor, "Expected expression after PHASE");
        *cursor = skip_to_eos(p);
        return true;    // found PHASE but error
    }

    Expr* expr = expr_new();
    if (!expr_parse_tokens(expr, &p, false)) {
        // error already reported
        expr_free(expr);
        *cursor = skip_to_eos(p);
        return true;    // found PHASE but error
    }

    // create a directive statement for the PHASE
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = KW_PHASE;
    DL_APPEND(stmt->stmt.dir->exprs, expr);
    DL_APPEND(*stmts, stmt);

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
    return true;
}

static bool parse_dephase(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* p = *cursor;

    // first token must be DEPHASE
    if (!p || p->keyword != KW_DEPHASE) {
        return false;   // not DEPHASE
    }
    p = p->next;

    // create a directive statement for the DEPHASE
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = KW_DEPHASE;
    DL_APPEND(*stmts, stmt);

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
    return true;
}

static bool parse_listing(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* start = *cursor;
    if (!start || (start->keyword != KW_LSTON && start->keyword != KW_LSTOFF)) {
        return false;
    }

    const Token* p = start->next;
    if (!at_eos(p)) {
        *cursor = check_eos(p);
        return true;
    }

    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = start->keyword;
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_decl(Preproc* pp, const Token** cursor, Stmt** stmts,
                       Keyword kw1, Keyword kw2, Keyword kw3) {
    (void)pp;
    const Token* p = *cursor;

    // first token must be one of the three keywords
    if (!(p && (p->keyword == kw1 || p->keyword == kw2 || p->keyword == kw3))) {
        return false;   // not DECL
    }
    p = p->next;

    // next tokens must be a comma-separated list of identifiers
    if (!(p && p->type == TK_IDENT)) {
        error_at_token(*cursor, "Expected identifier list after %s",
                       keyword_to_string(kw1));
        *cursor = skip_to_eos(p);
        return true;    // found DECL but error
    }

    // create a directive statement for the EXTERN
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = kw1;
    DL_APPEND(*stmts, stmt);

    // now collect the identifiers and add them to the directive's names list
    while (p && p->type == TK_IDENT) {
        NameEntry* name_entry = name_entry_new(p->value.str_value);
        DL_APPEND(stmt->stmt.dir->names, name_entry);
        p = p->next;
        if (p && p->type == TK_COMMA) {
            p = p->next; // skip comma
        }
        else {
            break; // no more identifiers
        }
    }

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
    return true;
}

static bool parse_extern(Preproc* pp, const Token** cursor, Stmt** stmts) {
    return parse_decl(pp, cursor, stmts, KW_EXTERN, KW_XREF, KW_LIB);
}

static bool parse_public(Preproc* pp, const Token** cursor, Stmt** stmts) {
    return parse_decl(pp, cursor, stmts, KW_PUBLIC, KW_XDEF, KW_XLIB);
}

static bool parse_global(Preproc* pp, const Token** cursor, Stmt** stmts) {
    return parse_decl(pp, cursor, stmts, KW_GLOBAL, KW_GLOBAL, KW_GLOBAL);
}

static bool parse_defc(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* p = *cursor;

    // first token must be DEFC or DC
    if (!(p && (p->keyword == KW_DEFC || p->keyword == KW_DC))) {
        return false;   // not DEFC or DC
    }
    p = p->next;

    // next there must be an identifier
    if (!p || p->type != TK_IDENT) {
        error_at_token(*cursor, "Expected identifier after DEFC");
        *cursor = skip_to_eos(p);
        return true;    // found DEFC but error
    }
    const char* name = p->value.str_value;
    p = p->next;

    // next there must be a '='
    if (!p || p->type != TK_EQUAL) {
        error_at_token(*cursor, "Expected '=' after identifier in DEFC");
        *cursor = skip_to_eos(p);
        return true;    // found DEFC but error
    }
    p = p->next;

    // next token must be an expression for the DEFC value
    if (!p || at_eos(p)) {
        error_at_token(*cursor, "Expected expression after DEFC");
        *cursor = skip_to_eos(p);
        return true;    // found DEFC but error
    }

    Expr* expr = expr_new();
    if (!expr_parse_tokens(expr, &p, false)) {
        // error already reported
        expr_free(expr);
        *cursor = skip_to_eos(p);
        return true;    // found DEFC but error
    }

    // create a directive statement for the DEFC statement
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = KW_DEFC;
    NameEntry* name_entry = name_entry_new(name);
    DL_APPEND(stmt->stmt.dir->names, name_entry);
    DL_APPEND(stmt->stmt.dir->exprs, expr);
    DL_APPEND(*stmts, stmt);

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
    return true;
}

static bool block_next_line(Preproc* pp, Token** tokens,
                            const Token** cursor) {
    while (at_eol(*cursor)) {
        Token* line = NULL;
        if (!preproc_next_block_line(pp, &line)) {
            *cursor = NULL;
            return false;
        }
        DL_CONCAT(*tokens, line);
        *cursor = line;
    }
    return true;
}

static bool parse_defgroup(Preproc* pp, Token** tokens,
                           const Token** cursor, Stmt** stmts) {
    const Token* start = *cursor;
    const Token* p = start;

    if (!(p && p->keyword == KW_DEFGROUP)) {
        return false;
    }
    p = p->next;

    if (!block_next_line(pp, tokens, &p)) {
        error_at_token(start, "Expected '{' after DEFGROUP");
        *cursor = NULL;
        return true;
    }
    if (p->type != TK_LEFT_BRACE) {
        error_at_token(p, "Expected '{' after DEFGROUP");
        *cursor = skip_to_eos(p);
        return true;
    }
    p = p->next;

    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = KW_DEFGROUP;
    bool valid = true;

    for (;;) {
        if (!block_next_line(pp, tokens, &p)) {
            error_at_token(start, "Expected '}' to close DEFGROUP");
            stmt_free(stmt);
            *cursor = NULL;
            return true;
        }
        if (p->type == TK_RIGHT_BRACE) {
            p = p->next;
            break;
        }
        if (p->type != TK_IDENT) {
            error_at_token(p, "Expected an identifier in DEFGROUP");
            valid = false;
        }
        else {
            DefgroupEntry* entry = defgroup_entry_new(p->value.str_value);
            DL_APPEND(stmt->stmt.dir->defgroup, entry);
            p = p->next;

            if (p && p->type == TK_EQUAL) {
                p = p->next;
                if (!block_next_line(pp, tokens, &p)) {
                    error_at_token(start, "Expected an expression in DEFGROUP");
                    stmt_free(stmt);
                    *cursor = NULL;
                    return true;
                }
                if (p->type == TK_RIGHT_BRACE || p->type == TK_COMMA) {
                    error_at_token(p, "Expected an expression in DEFGROUP");
                    valid = false;
                }
                else {
                    entry->expr = expr_new();
                    if (!expr_parse_tokens(entry->expr, &p, false)) {
                        valid = false;
                    }
                }
            }

            if (valid && p && p->type == TK_COMMA) {
                p = p->next;
                continue;
            }
            if (valid && (at_eol(p) || p->type == TK_RIGHT_BRACE)) {
                continue;
            }
            if (valid) {
                error_at_token(p, "Expected ',' or '}' in DEFGROUP");
                valid = false;
            }
        }

        while (p && !at_eol(p) && p->type != TK_RIGHT_BRACE) {
            p = p->next;
        }
    }

    if (valid) {
        DL_APPEND(*stmts, stmt);
    }
    else {
        stmt_free(stmt);
    }
    *cursor = check_eos(p);
    return true;
}

static bool parse_defvars_type(const Token** cursor, DefvarsType* type) {
    const Token* p = *cursor;
    if (!p || p->keyword != KW_DS || !p->next ||
            p->next->type != TK_DOT || !p->next->next ||
            p->next->next->type != TK_IDENT) {
        return false;
    }
    const char* suffix = p->next->next->value.str_value;
    if (suffix[0] == '\0' || suffix[1] != '\0') {
        return false;
    }
    switch (ascii_toupper(suffix[0])) {
    case 'B':
        *type = DS_BYTE;
        break;
    case 'W':
        *type = DS_WORD;
        break;
    case 'P':
        *type = DS_PTR;
        break;
    case 'Q':
        *type = DS_QUAD;
        break;
    default:
        return false;
    }
    *cursor = p->next->next->next;
    return true;
}

static bool parse_defvars(Preproc* pp, Token** tokens,
                          const Token** cursor, Stmt** stmts) {
    const Token* start = *cursor;
    const Token* p = start;
    if (!(p && p->keyword == KW_DEFVARS)) {
        return false;
    }
    p = p->next;

    if (at_eol(p) || p->type == TK_LEFT_BRACE) {
        error_at_token(start, "Expected an expression after DEFVARS");
        *cursor = skip_to_eos(p);
        return true;
    }

    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = KW_DEFVARS;
    Expr* base = expr_new();
    DL_APPEND(stmt->stmt.dir->exprs, base);
    if (!expr_parse_tokens(base, &p, false)) {
        stmt_free(stmt);
        *cursor = skip_to_eos(p);
        return true;
    }

    if (!block_next_line(pp, tokens, &p)) {
        error_at_token(start, "Expected '{' after DEFVARS");
        stmt_free(stmt);
        *cursor = NULL;
        return true;
    }
    if (p->type != TK_LEFT_BRACE) {
        error_at_token(p, "Expected '{' after DEFVARS");
        stmt_free(stmt);
        *cursor = skip_to_eos(p);
        return true;
    }
    p = p->next;
    bool valid = true;

    for (;;) {
        if (!block_next_line(pp, tokens, &p)) {
            error_at_token(start, "Expected '}' to close DEFVARS");
            stmt_free(stmt);
            *cursor = NULL;
            return true;
        }
        if (p->type == TK_RIGHT_BRACE) {
            p = p->next;
            break;
        }

        const char* name = NULL;
        DefvarsType type = DS_BYTE;
        if (p->type == TK_IDENT &&
                !(p->keyword == KW_DS && p->next && p->next->type == TK_DOT)) {
            name = p->value.str_value;
            p = p->next;
        }

        if (name && (at_eol(p) || p->type == TK_RIGHT_BRACE)) {
            DefvarsEntry* entry = defvars_entry_new(name, type);
            DL_APPEND(stmt->stmt.dir->defvars, entry);
            continue;
        }

        if (!parse_defvars_type(&p, &type)) {
            error_at_token(p ? p : start, "Expected DS.B, DS.W, DS.P or DS.Q in DEFVARS");
            valid = false;
        }
        else if (at_eol(p) || p->type == TK_RIGHT_BRACE) {
            error_at_token(p ? p : start, "Expected a count in DEFVARS");
            valid = false;
        }
        else {
            DefvarsEntry* entry = defvars_entry_new(name, type);
            DL_APPEND(stmt->stmt.dir->defvars, entry);
            entry->count_expr = expr_new();
            if (!expr_parse_tokens(entry->count_expr, &p, false)) {
                valid = false;
            }
            else if (!at_eol(p) && p->type != TK_RIGHT_BRACE) {
                error_at_token(p, "Expected end of line or '}' in DEFVARS");
                valid = false;
            }
            else {
                continue;
            }
        }
        while (p && !at_eol(p) && p->type != TK_RIGHT_BRACE) {
            p = p->next;
        }
    }

    if (valid) {
        DL_APPEND(*stmts, stmt);
    }
    else {
        stmt_free(stmt);
    }
    *cursor = check_eos(p);
    return true;
}

static bool parse_float(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* start = *cursor;
    if (!start || start->keyword != KW_FLOAT) {
        return false;
    }

    Token* p = start->next;
    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = KW_FLOAT;
    for (;;) {
        if (at_eos(p) || p->type == TK_COMMA) {
            error_at_token(p ? p : start, "Expected a floating-point expression in FLOAT");
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }

        double value;
        if (!parse_eval_float(&p, &value)) {
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }
        FloatEntry* entry = float_entry_new(value);
        DL_APPEND(stmt->stmt.dir->floats, entry);
        if (p && p->type == TK_COMMA) {
            p = p->next;
        }
        else {
            break;
        }
    }

    if (!at_eos(p)) {
        *cursor = check_eos(p);
        stmt_free(stmt);
        return true;
    }
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_os_call(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* start = *cursor;
    if (!(start && (start->keyword == KW_CALL_OZ ||
                    start->keyword == KW_CALL_PKG ||
                    start->keyword == KW_FPP || start->keyword == KW_INVOKE))) {
        return false;
    }

    const Token* p = start->next;
    if (at_eos(p)) {
        error_at_token(start, "Expected an expression after %s",
                       keyword_to_string(start->keyword));
        *cursor = skip_to_eos(p);
        return true;
    }

    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = start->keyword;
    Expr* expr = expr_new();
    DL_APPEND(stmt->stmt.dir->exprs, expr);
    if (!expr_parse_tokens(expr, &p, false)) {
        stmt_free(stmt);
        *cursor = skip_to_eos(p);
        return true;
    }
    if (!at_eos(p)) {
        *cursor = check_eos(p);
        stmt_free(stmt);
        return true;
    }

    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_copper(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* start = *cursor;
    if (!start || start->keyword != KW_CU) {
        return false;
    }
    const Token* p = start->next;
    if (!p || p->type != TK_DOT || !p->next || p->next->type != TK_IDENT) {
        error_at_token(start, "Expected CU.WAIT, CU.MOVE, CU.STOP or CU.NOP");
        *cursor = skip_to_eos(p);
        return true;
    }
    p = p->next;
    const char* name = spool_printf("CU.%s", p->value.str_value);
    Keyword directive = keyword_lookup(name, strlen(name));
    if (directive != KW_CU_WAIT && directive != KW_CU_MOVE &&
            directive != KW_CU_STOP && directive != KW_CU_NOP) {
        error_at_token(p, "Expected CU.WAIT, CU.MOVE, CU.STOP or CU.NOP");
        *cursor = skip_to_eos(p);
        return true;
    }
    p = p->next;

    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = directive;
    int count = (directive == KW_CU_WAIT || directive == KW_CU_MOVE) ? 2 : 0;
    for (int i = 0; i < count; i++) {
        if (i > 0) {
            if (!p || p->type != TK_COMMA) {
                error_at_token(p ? p : start, "Expected ',' in %s",
                               keyword_to_string(directive));
                stmt_free(stmt);
                *cursor = skip_to_eos(p);
                return true;
            }
            p = p->next;
        }
        if (at_eos(p) || p->type == TK_COMMA) {
            error_at_token(p ? p : start, "Expected an expression in %s",
                           keyword_to_string(directive));
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }
        Expr* expr = expr_new();
        DL_APPEND(stmt->stmt.dir->exprs, expr);
        if (!expr_parse_tokens(expr, &p, false)) {
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }
    }
    if (!at_eos(p)) {
        *cursor = check_eos(p);
        stmt_free(stmt);
        return true;
    }
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_dma(Preproc* pp, Token** tokens,
                      const Token** cursor, Stmt** stmts) {
    const Token* start = *cursor;
    if (!start || start->keyword != KW_DMA) {
        return false;
    }
    const Token* p = start->next;
    if (!p || p->type != TK_DOT || !p->next || p->next->type != TK_IDENT) {
        error_at_token(start, "Expected DMA.WR0 to DMA.WR6 or DMA.CMD");
        *cursor = skip_to_eos(p);
        return true;
    }
    p = p->next;
    const char* name = spool_printf("DMA.%s", p->value.str_value);
    Keyword directive = keyword_lookup(name, strlen(name));
    if (directive == KW_DMA_CMD) {
        directive = KW_DMA_WR6;
    }
    if (directive != KW_DMA_WR0 && directive != KW_DMA_WR1 &&
            directive != KW_DMA_WR2 && directive != KW_DMA_WR3 &&
            directive != KW_DMA_WR4 && directive != KW_DMA_WR5 &&
            directive != KW_DMA_WR6) {
        error_at_token(p, "Expected DMA.WR0 to DMA.WR6 or DMA.CMD");
        *cursor = skip_to_eos(p);
        return true;
    }
    p = p->next;

    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = directive;
    for (;;) {
        if (at_eos(p) || p->type == TK_COMMA) {
            error_at_token(p ? p : start, "Expected an expression in %s",
                           keyword_to_string(directive));
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }
        Expr* expr = expr_new();
        DL_APPEND(stmt->stmt.dir->exprs, expr);
        if (!expr_parse_tokens(expr, &p, false)) {
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }
        if (!p || p->type != TK_COMMA) {
            break;
        }
        const Token* comma = p;
        p = p->next;
        if (at_eol(p) && !block_next_line(pp, tokens, &p)) {
            error_at_token(comma, "Expected an expression in %s",
                           keyword_to_string(directive));
            stmt_free(stmt);
            *cursor = NULL;
            return true;
        }
    }
    if (!at_eos(p)) {
        *cursor = check_eos(p);
        stmt_free(stmt);
        return true;
    }
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_mmu(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* start = *cursor;
    if (!start || start->keyword != KW_MMU) {
        return false;
    }

    const Token* p = start->next;
    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = KW_MMU;
    for (int i = 0; i < 2; i++) {
        if (i > 0) {
            if (!p || p->type != TK_COMMA) {
                error_at_token(p ? p : start, "Expected ',' in MMU");
                stmt_free(stmt);
                *cursor = skip_to_eos(p);
                return true;
            }
            p = p->next;
        }
        if (at_eos(p) || p->type == TK_COMMA) {
            error_at_token(p ? p : start, "Expected an expression in MMU");
            stmt_free(stmt);
            *cursor = skip_to_eos(p);
            return true;
        }
        if (i == 1 && p->keyword == KW_A && at_eos(p->next)) {
            stmt->stmt.dir->mmu_reg = KW_A;
            p = p->next;
        }
        else {
            Expr* expr = expr_new();
            DL_APPEND(stmt->stmt.dir->exprs, expr);
            if (!expr_parse_tokens(expr, &p, false)) {
                stmt_free(stmt);
                *cursor = skip_to_eos(p);
                return true;
            }
        }
    }
    if (!at_eos(p)) {
        *cursor = check_eos(p);
        stmt_free(stmt);
        return true;
    }
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

//-----------------------------------------------------------------------------
// Opcode parsing functions
//-----------------------------------------------------------------------------
static bool keyword_is_opcode_prefix(Keyword kw) {
    static const bool is_prefix[] = {
#define X(name) [name] = true,
#include "asm_prefixes.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_prefix) / sizeof(is_prefix[0]) &&
           is_prefix[kw];
}

static bool keyword_is_opcode(Keyword kw) {
    static const bool is_opcode[] = {
#define X(name) [name] = true,
#include "asm_opcodes.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_opcode) / sizeof(is_opcode[0]) &&
           is_opcode[kw];
}

static bool keyword_is_opcode_suffix(Keyword kw) {
    static const bool is_suffix[] = {
#define X(name) [name] = true,
#include "asm_suffixes.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_suffix) / sizeof(is_suffix[0]) &&
           is_suffix[kw];
}

static bool keyword_is_bit_opcode(Keyword kw) {
    static const bool is_bit[] = {
#define X(name) [name] = true,
#include "asm_bit_opcodes.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_bit) / sizeof(is_bit[0]) &&
           is_bit[kw];
}

static bool keyword_is_and_opcode(Keyword kw) {
    static const bool is_and[] = {
#define X(name) [name] = true,
#include "asm_and_opcodes.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_and) / sizeof(is_and[0]) &&
           is_and[kw];
}

static bool keyword_is_rot_opcode(Keyword kw) {
    static const bool is_rot[] = {
#define X(name) [name] = true,
#include "asm_rot_opcodes.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_rot) / sizeof(is_rot[0]) &&
           is_rot[kw];
}

static bool keyword_is_flag_opcode(Keyword kw) {
    static const bool is_flag_opcode[] = {
#define X(name) [name] = true,
#include "asm_flag_opcodes.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_flag_opcode) / sizeof(is_flag_opcode[0]) &&
           is_flag_opcode[kw];
}

static bool keyword_is_flag(Keyword kw) {
    static const bool is_flag[] = {
#define X(name) [name] = true,
#include "asm_flags.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_flag) / sizeof(is_flag[0]) &&
           is_flag[kw];
}

static bool keyword_is_reg(Keyword kw) {
    static const bool is_reg[] = {
#define X(name) [name] = true,
#include "asm_regs.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_reg) / sizeof(is_reg[0]) &&
           is_reg[kw];
}

static bool keyword_is_seg_reg(Keyword kw) {
    static const bool is_seg_reg[] = {
#define X(name) [name] = true,
#include "asm_seg_regs.def"
#undef X
    };

    return kw >= 0 &&
           (size_t)kw < sizeof(is_seg_reg) / sizeof(is_seg_reg[0]) &&
           is_seg_reg[kw];
}

static bool parse_prefixes(const Token** cursor, Opcode* opcode) {
    const Token* p = *cursor;
    while (p && keyword_is_opcode_prefix(p->keyword)) {
        if (opcode->num_prefixes >= MAX_ASM_PREFIXES) {
            error_at_token(*cursor, "Maximum number of prefixes %d reached",
                           MAX_ASM_PREFIXES);
            return false;
        }
        opcode->prefixes[opcode->num_prefixes++] = p->keyword;
        p = p->next;
    }
    *cursor = p;
    return true;
}

static bool parse_opcode(const Token** cursor, Opcode* opcode) {
    const Token* p = *cursor;
    if (!p || p->type != TK_IDENT || !keyword_is_opcode(p->keyword)) {
        return false;   // not an opcode
    }

    opcode->opcode = p->keyword;
    p = p->next;
    *cursor = p;
    return true;
}

static bool parse_suffix(const Token** cursor, Opcode* opcode) {
    const Token* p = *cursor;
    if (p && p->type == TK_DOT &&
            p->next && keyword_is_opcode_suffix(p->next->keyword)
       ) {
        opcode->suffix = p->next->keyword;
        p = p->next->next;
        *cursor = p;
        return true;
    }

    return true;    // suffix is optional, so return true even if not present
}

static bool parse_operand(const Token** cursor, Opcode* opcode) {
    const Token* p = *cursor;

    if (opcode->num_operands >= MAX_ASM_OPERANDS) {
        error_at_token(*cursor, "Maximum number of operands %d reached",
                       MAX_ASM_OPERANDS);
        return false;
    }

    // register, e.g. hl
    if (p && keyword_is_reg(p->keyword) &&
            p->next && at_end_operand(p->next)) {
        // operand is a register
        opcode->operands[opcode->num_operands].type = OPERAND_REG;
        opcode->operands[opcode->num_operands].reg = p->keyword;
        opcode->num_operands++;
        *cursor = p->next;
        return true;
    }

    // indirect register, e.g. (hl)
    if (p && p->type == TK_LEFT_PAREN &&
            p->next && keyword_is_reg(p->next->keyword) &&
            p->next->next && p->next->next->type == TK_RIGHT_PAREN &&
            at_end_operand(p->next->next->next)) {
        // operand is an indirect register
        opcode->operands[opcode->num_operands].type = OPERAND_INDIRECT;
        opcode->operands[opcode->num_operands].reg = p->next->keyword;
        opcode->num_operands++;
        *cursor = p->next->next->next;
        return true;
    }

    // indirect register with post-increment, e.g. (hl+), (hl-)
    if (p && p->type == TK_LEFT_PAREN &&
            p->next && keyword_is_reg(p->next->keyword) &&
            p->next->next &&
            (p->next->next->type == TK_PLUS || p->next->next->type == TK_MINUS) &&
            p->next->next->next && p->next->next->next->type == TK_RIGHT_PAREN &&
            at_end_operand(p->next->next->next->next)) {
        // operand is an indirect register
        opcode->operands[opcode->num_operands].type = OPERAND_INDIRECT;
        opcode->operands[opcode->num_operands].reg = p->next->keyword;
        opcode->operands[opcode->num_operands].post_increment =
            (p->next->next->type == TK_PLUS) ? 1 : -1;
        opcode->num_operands++;
        *cursor = p->next->next->next->next;
        return true;
    }

    // based addressing, e.g. sp+N
    if (p && keyword_is_reg(p->keyword) &&
            p->next && (p->next->type == TK_PLUS || p->next->type == TK_MINUS) &&
            p->next->next && !at_end_operand(p->next->next)) {
        // operand is a based addressing
        Keyword base_reg = p->keyword;
        Expr* offset_expr = expr_new();
        p = p->next; // skip the register, point at the '+' or '-' token
        if (!expr_parse_tokens(offset_expr, &p, false)) {
            expr_free(offset_expr);
            return false;
        }
        if (!at_end_operand(p)) {
            *cursor = check_end_operand(p);
            expr_free(offset_expr);
            return false;
        }

        opcode->operands[opcode->num_operands].type = OPERAND_BASED;
        opcode->operands[opcode->num_operands].reg = base_reg;
        opcode->operands[opcode->num_operands].expr = offset_expr;
        opcode->num_operands++;
        *cursor = p;
        return true;
    }

    // indexed addressing, e.g. (ix+N)
    if (p && p->type == TK_LEFT_PAREN &&
            p->next && keyword_is_reg(p->next->keyword) &&
            p->next->next && (p->next->next->type == TK_PLUS
                              || p->next->next->type == TK_MINUS) &&
            p->next->next->next && !at_end_operand(p->next->next->next)) {
        // operand is a indexed addressing
        Keyword base_reg = p->next->keyword;
        Expr* offset_expr = expr_new();
        p = p->next->next; // skip the register, point at the '+' or '-' token
        if (!expr_parse_tokens(offset_expr, &p, false)) {
            expr_free(offset_expr);
            return false;
        }
        if (!(p && p->type == TK_RIGHT_PAREN)) {
            error_at_token(p, "Expected ')' in indexed addressing, found '%s'",
                           p ? "end of input" : p->text);
            expr_free(offset_expr);
            return false;
        }
        p = p->next;
        if (!at_end_operand(p)) {
            *cursor = check_end_operand(p);
            expr_free(offset_expr);
            return false;
        }

        opcode->operands[opcode->num_operands].type = OPERAND_INDEXED;
        opcode->operands[opcode->num_operands].reg = base_reg;
        opcode->operands[opcode->num_operands].expr = offset_expr;
        opcode->num_operands++;
        *cursor = p;
        return true;
    }

    // bit operation operand, e.g. <set 0>, (ix+126)
    if (p && keyword_is_bit_opcode(p->keyword) &&
            p->next && !at_end_operand(p->next)) {
        // operand is bit operation with bit number
        Expr* expr = expr_new();
        p = p->next; // skip the bit operation
        if (!expr_parse_tokens(expr, &p, false)) {
            expr_free(expr);
            return false;
        }
        if (!at_end_operand(p)) {
            *cursor = check_end_operand(p);
            expr_free(expr);
            return false;
        }

        opcode->operands[opcode->num_operands].type = OPERAND_BIT_OP;
        opcode->operands[opcode->num_operands].expr = expr;
        opcode->num_operands++;
        *cursor = p;
        return true;
    }

    // rotate operation operand, e.g. rr (ix+0)
    if (p && keyword_is_rot_opcode(p->keyword) &&
            p->next && p->next->type == TK_LEFT_PAREN &&
            p->next->next && keyword_is_reg(p->next->next->keyword) &&
            p->next->next->next &&
            (p->next->next->next->type == TK_PLUS ||
             p->next->next->next->type == TK_MINUS)) {
        // operand is rotate operation with indexed register
        Keyword rot_op = p->keyword;
        Keyword base_reg = p->next->next->keyword;
        p = p->next->next->next; // point to '+' or '-'
        Expr* offset_expr = expr_new();
        if (!expr_parse_tokens(offset_expr, &p, false)) {
            expr_free(offset_expr);
            return false;
        }
        if (!(p && p->type == TK_RIGHT_PAREN)) {
            error_at_token(p, "Expected ')' in indexed addressing, found '%s'",
                           p ? "end of input" : p->text);
            expr_free(offset_expr);
            return false;
        }
        p = p->next;
        if (!at_end_operand(p)) {
            *cursor = check_end_operand(p);
            expr_free(offset_expr);
            return false;
        }

        opcode->operands[opcode->num_operands].type = OPERAND_ROT_OP;
        opcode->operands[opcode->num_operands].opcode = rot_op;
        opcode->operands[opcode->num_operands].reg = base_reg;
        opcode->operands[opcode->num_operands].expr = offset_expr;
        opcode->num_operands++;
        *cursor = p;
        return true;
    }

    // rotate operation operand, e.g. rr (ix)
    if (p && keyword_is_rot_opcode(p->keyword) &&
            p->next && p->next->type == TK_LEFT_PAREN &&
            p->next->next && keyword_is_reg(p->next->next->keyword) &&
            p->next->next->next && p->next->next->next->type == TK_RIGHT_PAREN &&
            at_end_operand(p->next->next->next->next)) {
        // operand is rotate operation with indexed register
        Keyword rot_op = p->keyword;
        Keyword base_reg = p->next->next->keyword;
        p = p->next->next->next->next; // point to after ')'

        opcode->operands[opcode->num_operands].type = OPERAND_ROT_OP;
        opcode->operands[opcode->num_operands].opcode = rot_op;
        opcode->operands[opcode->num_operands].reg = base_reg;
        opcode->operands[opcode->num_operands].expr = NULL;
        opcode->num_operands++;
        *cursor = p;
        return true;
    }

    // and/or/xor (hl')
    if (p && keyword_is_and_opcode(p->keyword) &&
            p->next && p->next->type == TK_LEFT_PAREN &&
            p->next->next && keyword_is_reg(p->next->next->keyword) &&
            p->next->next->next && p->next->next->next->type == TK_RIGHT_PAREN &&
            at_end_operand(p->next->next->next->next)) {
        // operand is and/or/xor operation with indexed register
        Keyword and_op = p->keyword;
        Keyword reg = p->next->next->keyword;
        p = p->next->next->next->next; // point to after ')'

        opcode->operands[opcode->num_operands].type = OPERAND_AND_OP;
        opcode->operands[opcode->num_operands].opcode = and_op;
        opcode->operands[opcode->num_operands].reg = reg;
        opcode->operands[opcode->num_operands].expr = NULL;
        opcode->num_operands++;
        *cursor = p;
        return true;
    }

    // segmented memory addressing, e.g. (a:N)
    if (p && p->type == TK_LEFT_PAREN &&
            p->next && keyword_is_seg_reg(p->next->keyword) &&
            p->next->next && p->next->next->type == TK_COLON &&
            p->next->next->next && !at_end_operand(p->next->next->next)) {
        // operand is a segmented memory addressing
        Keyword reg = p->next->keyword;
        Expr* expr = expr_new();
        p = p->next->next->next; // skip the "(reg:" tokens
        if (!expr_parse_tokens(expr, &p, false)) {
            expr_free(expr);
            return false;
        }
        if (!(p && p->type == TK_RIGHT_PAREN)) {
            error_at_token(p, "Expected ')' in memory addressing, found '%s'",
                           p ? p->text : "end of line");
            expr_free(expr);
            return false;
        }
        p = p->next;
        if (!at_end_operand(p)) {
            *cursor = check_end_operand(p);
            expr_free(expr);
            return false;
        }

        opcode->operands[opcode->num_operands].type = OPERAND_SEG_MEM;
        opcode->operands[opcode->num_operands].reg = reg;
        opcode->operands[opcode->num_operands].expr = expr;
        opcode->num_operands++;
        *cursor = p;
        return true;
    }

    // memory addressing, e.g. (N)
    if (p && p->type == TK_LEFT_PAREN &&
            p->next && !at_end_operand(p->next)) {
        // operand is a memory addressing
        Expr* expr = expr_new();
        p = p->next; // skip the '(' token
        if (!expr_parse_tokens(expr, &p, false)) {
            expr_free(expr);
            return false;
        }
        if (!(p && p->type == TK_RIGHT_PAREN)) {
            error_at_token(p, "Expected ')' in memory addressing, found '%s'",
                           p ? p->text : "end of line");
            expr_free(expr);
            return false;
        }
        p = p->next;
        if (!at_end_operand(p)) {
            *cursor = check_end_operand(p);
            expr_free(expr);
            return false;
        }

        opcode->operands[opcode->num_operands].type = OPERAND_MEM;
        opcode->operands[opcode->num_operands].expr = expr;
        opcode->num_operands++;
        *cursor = p;
        return true;
    }

    // immediate addressing, e.g. N
    if (p && !at_end_operand(p)) {
        // operand is a immediate addressing
        Expr* expr = expr_new();
        if (!expr_parse_tokens(expr, &p, false)) {
            expr_free(expr);
            return false;
        }
        if (!at_end_operand(p)) {
            *cursor = check_end_operand(p);
            expr_free(expr);
            return false;
        }

        opcode->operands[opcode->num_operands].type = OPERAND_IMM;
        opcode->operands[opcode->num_operands].expr = expr;
        opcode->num_operands++;
        *cursor = p;
        return true;
    }

    error_at_token(p, "Cannot parse operand, found '%s'",
                   p ? p->text : "end of line");

    return false;
}

static bool parse_instruction(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* p = *cursor;

    if (!p || p->type != TK_IDENT) {
        return false;   // not an opcode
    }

    // parse prefixes, opcode and suffix
    Opcode* opcode = opcode_new(KW_NONE);
    if (!parse_prefixes(&p, opcode) ||  // too many prefixes
            !parse_opcode(&p, opcode) ||    // not recognized as an opcode
            !parse_suffix(&p, opcode)       // always true
       ) {
        opcode_free(opcode);
        *cursor = p;
        return false;   // not an opcode
    }

    // parse flag, if any
    if (keyword_is_flag_opcode(opcode->opcode) &&
            p && keyword_is_flag(p->keyword)) {
        opcode->flag = p->keyword;    // collect flag
        p = p->next;

        if (p && p->type == TK_COMMA) {
            p = p->next;        // skip comma if any
        }
    }

    // parse operands
    while (!at_eol(p)) {
        if (!parse_operand(&p, opcode)) {
            error_at_token(p, "Expected an operand, found '%s'", p->text);
            opcode_free(opcode);
            *cursor = skip_to_eos(p);
            return true;    // found opcode but error
        }
        if (p->type == TK_COMMA) {
            p = p->next;    // skip comma
            continue;
        }
        else {
            break;  // no more operands
        }
    }

    Stmt* stmt = stmt_new(STMT_OPCODE, (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.opc = opcode;
    DL_APPEND(*stmts, stmt);

    *cursor = check_eos(p);
    return true;
}

//-----------------------------------------------------------------------------
// Top level parser function
//-----------------------------------------------------------------------------
static bool parse_stmt(Preproc* pp, Token** tokens,
                       const Token** cursor, Stmt** stmts) {

    if (parse_mmu(pp, cursor, stmts)) {
        return true;
    }
    if (parse_dma(pp, tokens, cursor, stmts)) {
        return true;
    }
    if (parse_copper(pp, cursor, stmts)) {
        return true;
    }
    if (parse_os_call(pp, cursor, stmts)) {
        return true;
    }
    if (parse_module(pp, cursor, stmts)) {
        return true;
    }
    if (parse_section(pp, cursor, stmts)) {
        return true;
    }
    if (parse_org(pp, cursor, stmts)) {
        return true;
    }
    if (parse_align(pp, cursor, stmts)) {
        return true;
    }
    if (parse_phase(pp, cursor, stmts)) {
        return true;
    }
    if (parse_dephase(pp, cursor, stmts)) {
        return true;
    }
    if (parse_listing(pp, cursor, stmts)) {
        return true;
    }
    if (parse_float(pp, cursor, stmts)) {
        return true;
    }
    if (parse_extern(pp, cursor, stmts)) {
        return true;
    }
    if (parse_public(pp, cursor, stmts)) {
        return true;
    }
    if (parse_global(pp, cursor, stmts)) {
        return true;
    }
    if (parse_defc(pp, cursor, stmts)) {
        return true;
    }
    if (parse_defb(pp, cursor, stmts)) {
        return true;
    }
    if (parse_defw(pp, cursor, stmts)) {
        return true;
    }
    if (parse_defw_be(pp, cursor, stmts)) {
        return true;
    }
    if (parse_defp(pp, cursor, stmts)) {
        return true;
    }
    if (parse_defq(pp, cursor, stmts)) {
        return true;
    }
    if (parse_defs(pp, cursor, stmts)) {
        return true;
    }
    if (parse_defgroup(pp, tokens, cursor, stmts)) {
        return true;
    }
    if (parse_defvars(pp, tokens, cursor, stmts)) {
        return true;
    }
    if (parse_instruction(pp, cursor, stmts)) {
        return true;
    }

    return false;
}

static void parse_line(Preproc* pp, Token** tokens, Stmt** stmts) {
    const Token* p = *tokens;
    if (*tokens == NULL) {
        return; // empty line
    }

    // first check for EQU or label
    if (parse_label_equ(pp, &p, stmts)) {
        // EQU handled, p advanced to next token
    }
    else if (parse_label(pp, &p, stmts)) {
        // label handled, p advanced to next token
    }

    // parse the rest of the line as a list of statements
    while (!at_eol(p)) {
        if (p->type == TK_BACKSLASH || p->type == TK_COLON) {
            // statement separator, skip to next token
            p = p->next;
            continue;
        }

        // EQU can appear after a label, so check again
        if (parse_label_equ(pp, &p, stmts)) {
            continue;
        }

        if (parse_stmt(pp, tokens, &p, stmts)) {
            continue;
        }

        // statement not recognized, report error and skip to end of line
        error_at_token(p, "Cannot parse '%s'", p->text);
        p = skip_to_eol(p);
    }
}

bool parse_source_file(const char* filename,
                       CpuType cpu_type, FloatType float_type,
                       ConstSymbol* const_symbols,
                       FileEntry* includes,
                       Stmt** stmts) {
    // initialize output statements
    *stmts = NULL;

    // open and start preprocessing of the source file
    Preproc* pp = preproc_new(cpu_type, float_type,
                              const_symbols, includes);
    if (!preproc_push_file(pp, filename, "<command-line>", 0)) {
        // error already reported
        preproc_free(pp);
        return false;
    }

    // read line by line
    Token* line_tokens = NULL;
    while (preproc_next_line(pp, &line_tokens)) {
        xassert(line_tokens != NULL);
        parse_line(pp, &line_tokens, stmts);
        tokens_free_all(&line_tokens);
    }

    preproc_free(pp);
    return g_errors.count == 0;
}
