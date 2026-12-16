//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "errors.h"
#include "lexer.h"
#include "parser.h"
#include "preproc.h"
#include "utils.h"
#include "utlist.h"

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
        error_at_token(cursor, "Unexpected token '%s' after statement",
                       cursor->text);
    }
    return skip_to_eos(cursor);
}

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
            p->next && p->next->type == TK_IDENT &&
            p->next->keyword != KW_ASSUME) {    // .assume adl=0/1 is not a label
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

static bool parse_assume(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* p = *cursor;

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
        error_at_token(*cursor, "Expected 'ADL=0' or 'ADL=1' after .ASSUME");
        *cursor = skip_to_eos(p);
        return true;    // found ASSUME but error
    }
    bool adl_value = (p->next->next->value.int_value == 1);
    p = p->next->next->next;

    // create a directive statement for the ASSUME
    Stmt* stmt = stmt_new(STMT_DIRECTIVE,
                          (*cursor)->filename, (*cursor)->line_num);
    stmt->stmt.dir->directive = KW_ASSUME;
    stmt->stmt.dir->args.adl = adl_value;
    DL_APPEND(*stmts, stmt);

    // check if parse consumed all tokens, advance to eos
    *cursor = check_eos(p);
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

static bool parse_setcpu(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* start = *cursor;
    if (!start || start->keyword != KW_SETCPU) {
        return false;
    }
    const Token* p = start->next;
    if (!p || p->type != TK_IDENT) {
        error_at_token(start, "Expected an identifier after SETCPU");
        *cursor = skip_to_eos(p);
        return true;
    }

    CpuType cpu = cpu_type_lookup(p->value.str_value);
    if (cpu == CPU_none) {
        error_at_token(p, "Unsupported CPU %s; use one of %s",
                       p->value.str_value, all_cpu_types());
        *cursor = skip_to_eos(p);
        return true;
    }
    p = p->next;
    if (!at_eos(p)) {
        *cursor = check_eos(p);
        return true;
    }

    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = KW_SETCPU;
    stmt->stmt.dir->args.cpu_type = cpu;
    DL_APPEND(*stmts, stmt);
    *cursor = p;
    return true;
}

static bool parse_setfloat(Preproc* pp, const Token** cursor, Stmt** stmts) {
    (void)pp;
    const Token* start = *cursor;
    if (!start || start->keyword != KW_SETFLOAT) {
        return false;
    }
    const Token* p = start->next;
    if (!p || p->type != TK_IDENT) {
        error_at_token(start, "Expected an identifier after SETFLOAT");
        *cursor = skip_to_eos(p);
        return true;
    }

    FloatType float_type = float_type_lookup(p->value.str_value);
    if (float_type == FLOAT_none) {
        error_at_token(p, "Unsupported float type %s; use one of %s",
                       p->value.str_value, all_float_types());
        *cursor = skip_to_eos(p);
        return true;
    }
    p = p->next;
    if (!at_eos(p)) {
        *cursor = check_eos(p);
        return true;
    }

    Stmt* stmt = stmt_new(STMT_DIRECTIVE, start->filename, start->line_num);
    stmt->stmt.dir->directive = KW_SETFLOAT;
    stmt->stmt.dir->args.float_type = float_type;
    DL_APPEND(*stmts, stmt);
    *cursor = p;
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
            stmt->stmt.dir->args.mmu_reg = KW_A;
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
    if (parse_assume(pp, cursor, stmts)) {
        return true;
    }
    if (parse_setcpu(pp, cursor, stmts)) {
        return true;
    }
    if (parse_setfloat(pp, cursor, stmts)) {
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
        error_at_token(p, "Don't know how to parse '%s'", p->text);
        p = skip_to_eol(p);
    }
}

bool parse_source_file(const char* filename,
                       ConstSymbol* const_symbols,
                       FileEntry* includes,
                       Module** module_out) {
    // initialize the output module
    const char* module_name = file_basename(filename);
    *module_out = module_new(module_name, filename);

    // open and start preprocessing of the source file
    Preproc* pp = preproc_new(const_symbols, includes);
    if (!preproc_push_file(pp, filename, "<command-line>", 0)) {
        // error already reported
        preproc_free(pp);
        return false;
    }

    // read line by line
    Token* line_tokens = NULL;
    while (preproc_next_line(pp, &line_tokens)) {
        xassert(line_tokens != NULL);
        parse_line(pp, &line_tokens, &((*module_out)->stmts));
        tokens_free_all(&line_tokens);
    }

    preproc_free(pp);
    return g_errors.count == 0;
}
