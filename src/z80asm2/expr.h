//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "lexer.h"
#include "utstring.h"
#include <stdbool.h>

//-----------------------------------------------------------------------------
typedef struct ConstSymbol ConstSymbol;
typedef struct Define Define;

//-----------------------------------------------------------------------------
typedef enum {
    OP_INT, OP_ASMPC, OP_IDENT,
    OP_UNARY_MINUS, OP_UNARY_NOT, OP_UNARY_BITWISE_NOT,
    OP_POWER, OP_MULTIPLY, OP_DIVIDE, OP_MODULO,
    OP_PLUS, OP_MINUS,
    OP_LEFT_SHIFT, OP_RIGHT_SHIFT,
    OP_BITWISE_AND, OP_BITWISE_XOR, OP_BITWISE_OR,
    OP_LOGICAL_AND, OP_LOGICAL_XOR, OP_LOGICAL_OR,
    OP_EQUAL, OP_NOT_EQUAL, OP_LESS_THAN, OP_LESS_THAN_EQUAL,
    OP_GREATER_THAN, OP_GREATER_THAN_EQUAL,
    OP_TERNARY_CONDITIONAL,
} OpType;

typedef struct ExprNode {
    OpType op;                      // operator type
    union {
        int int_value;              // valid if op == OP_INT
        const char* symbol_name;    // valid if op == OP_IDENT
    } value;
    struct ExprNode* next, * prev;  // linked list
} ExprNode;

//-----------------------------------------------------------------------------
typedef struct Expr {
    UT_string* text;    // expression text
    ExprNode* rpn;      // expression in Reverse Polish Notation
    const char* filename; // source filename for error reporting, in string pool
    int line_num;       // source line number for error reporting
    bool silent;
    struct Expr* next, * prev;  // linked list
} Expr;

Expr* expr_new(void);
void expr_free(Expr* expr);
void expr_free_all(Expr** head);

bool expr_parse_tokens(Expr* expr, const Token** cur_token, bool silent);
bool expr_parse_text(Expr* expr, const char* text,
                     const char* error_filename, int error_line_num);

//-----------------------------------------------------------------------------
// expression evaluation for constant expressions
//-----------------------------------------------------------------------------
bool int_pow(int base, int exp, int* result,
             const char* error_filename, int error_line_num);
bool int_divide(int a, int b, int* result,
                const char* error_filename, int error_line_num);
bool int_modulo(int a, int b, int* result,
                const char* error_filename, int error_line_num);

//-----------------------------------------------------------------------------
typedef struct ExprEvalContext {
    bool probe_const;               // probing for constant expression
    bool undef_is_zero;         // undefined symbols are considered zero
    ConstSymbol* const_symbols;
    Define* defines;
} ExprEvalContext;

bool expr_eval(const Expr* expr, ExprEvalContext* ctx, int* result);
void expr_dump(const Expr* expr);

//-----------------------------------------------------------------------------

bool expr_tokens_is_const(const Token* tokens, Define* defines,
                          int* result);
bool expr_tokens_if_expr(const Token* tokens, Define* defines,
                         int* result);
bool expr_tokens_rept_expr(const Token* tokens, Define* defines,
                           int* result);
bool expr_define_is_const(const char* name, Define* defines,
                          int* result);
