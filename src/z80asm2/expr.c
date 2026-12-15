//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "const_symbols.h"
#include "errors.h"
#include "expr.h"
#include "lexer.h"
#include "preproc.h"
#include "source.h"
#include "utils.h"
#include "utlist.h"
#include "utstring.h"
#include <stdbool.h>

//-----------------------------------------------------------------------------
// Expression
//-----------------------------------------------------------------------------
Expr* expr_new(void) {
    Expr* expr = xnew(Expr);
    utstring_new(expr->text);
    expr->rpn = NULL;
    expr->silent = false;
    return expr;
}

void expr_free(Expr* expr) {
    if (!expr) {
        return;
    }

    utstring_free(expr->text);

    // Free RPN linked list
    ExprNode* node, * tmp;
    DL_FOREACH_SAFE(expr->rpn, node, tmp) {
        DL_DELETE(expr->rpn, node);
        xfree(node);
    }

    xfree(expr);
}

void expr_free_all(Expr** head) {
    Expr* expr, * tmp;
    DL_FOREACH_SAFE(*head, expr, tmp) {
        DL_DELETE(*head, expr);
        expr_free(expr);
    }
}

//-----------------------------------------------------------------------------
// Recursive descent parsing functions
//-----------------------------------------------------------------------------
static bool expr_parse_ternary(Expr* expr, const Token** cur_token);

static ExprNode* expr_node_alloc(Expr* expr, OpType op) {
    ExprNode* node = xnew(ExprNode);
    node->op = op;
    DL_APPEND(expr->rpn, node);
    return node;
}

static bool expr_parse_primary(Expr* expr, const Token** cur_token) {
    if (*cur_token == NULL) {
        if (!expr->silent) {
            error_at_filename(expr->filename, expr->line_num,
                              "Unexpected end of expression");
        }
        return false;
    }

    const Token* token = *cur_token;
    switch (token->type) {
    case TK_ASMPC:
    case TK_DOLLAR:
        expr_node_alloc(expr, OP_ASMPC);
        *cur_token = (*cur_token)->next; // consume '$'
        return true;

    case TK_IDENT:
        expr_node_alloc(expr, OP_IDENT)
        ->value.symbol_name = token->value.str_value;
        *cur_token = (*cur_token)->next; // consume identifier
        return true;

    case TK_INT:
        expr_node_alloc(expr, OP_INT)
        ->value.int_value = token->value.int_value;
        *cur_token = (*cur_token)->next; // consume integer
        return true;

    case TK_FLOAT:
        expr_node_alloc(expr, OP_INT)
        ->value.int_value = (int)(token->value.float_value);
        *cur_token = (*cur_token)->next; // consume integer
        return true;

    case TK_EOL:
        if (!expr->silent) {
            error_at_filename(expr->filename, expr->line_num,
                              "Unexpected end of expression");
        }
        return false;

    case TK_STR:
    case TK_STRINGIZE:
    case TK_PLUS:
    case TK_MINUS:
    case TK_MULTIPLY:
    case TK_DIVIDE:
    case TK_MODULO:
    case TK_POWER:
    case TK_BITWISE_AND:
    case TK_BITWISE_OR:
    case TK_BITWISE_XOR:
    case TK_BITWISE_NOT:
    case TK_LEFT_SHIFT:
    case TK_RIGHT_SHIFT:
    case TK_LOGICAL_AND:
    case TK_LOGICAL_OR:
    case TK_LOGICAL_XOR:
    case TK_LOGICAL_NOT:
    case TK_EQUAL:
    case TK_NOT_EQUAL:
    case TK_LESS_THAN:
    case TK_LESS_THAN_EQUAL:
    case TK_GREATER_THAN:
    case TK_GREATER_THAN_EQUAL:
    case TK_LEFT_PAREN:
    case TK_RIGHT_PAREN:
    case TK_LEFT_BRACKET:
    case TK_RIGHT_BRACKET:
    case TK_LEFT_BRACE:
    case TK_RIGHT_BRACE:
    case TK_COMMA:
    case TK_COLON:
    case TK_DOT:
    case TK_QUESTION:
    case TK_HASH:
    case TK_DOUBLE_HASH:
    case TK_BACKSLASH:
    default:
        if (!expr->silent) {
            error_at_filename(token->filename, token->line_num,
                              "Unexpected token '%s' in expression",
                              token->text);
        }
        return false;
    }
}

static bool expr_parse_unary(Expr* expr, const Token** cur_token) {
    if (*cur_token == NULL) {
        if (!expr->silent) {
            error_at_filename(expr->filename, expr->line_num,
                              "Unexpected end of expression");
        }
        return false;
    }

    switch ((*cur_token)->type) {
    case TK_MINUS:
        *cur_token = (*cur_token)->next; // consume '-'
        if (!expr_parse_unary(expr, cur_token)) {
            return false;
        }
        expr_node_alloc(expr, OP_UNARY_MINUS);
        return true;

    case TK_PLUS:
        *cur_token = (*cur_token)->next; // consume '+'
        if (!expr_parse_unary(expr, cur_token)) {
            return false;
        }
        return true;

    case TK_BITWISE_NOT:
        *cur_token = (*cur_token)->next; // consume '~'
        if (!expr_parse_unary(expr, cur_token)) {
            return false;
        }
        expr_node_alloc(expr, OP_UNARY_BITWISE_NOT);
        return true;

    case TK_LOGICAL_NOT:
        *cur_token = (*cur_token)->next; // consume '!'
        if (!expr_parse_unary(expr, cur_token)) {
            return false;
        }
        expr_node_alloc(expr, OP_UNARY_NOT);
        return true;

    case TK_LEFT_PAREN:
    case TK_LEFT_BRACKET: {
        TokenType close_type = ((*cur_token)->type == TK_LEFT_PAREN) ?
                               TK_RIGHT_PAREN : TK_RIGHT_BRACKET;

        *cur_token = (*cur_token)->next; // consume '(' or '['
        if (!expr_parse_ternary(expr, cur_token)) {
            return false;
        }

        if (*cur_token == NULL || ((*cur_token)->type != close_type)) {
            if (!expr->silent) {
                error_at_filename(expr->filename,
                                  expr->line_num,
                                  "Expected '%c' in expression",
                                  (close_type == TK_RIGHT_PAREN) ? ')' : ']');
            }
            return false;
        }

        *cur_token = (*cur_token)->next; // consume ')' or ']'
        return true;
    }

    case TK_EOL:
    case TK_IDENT:
    case TK_INT:
    case TK_FLOAT:
    case TK_STR:
    case TK_STRINGIZE:
    case TK_MULTIPLY:
    case TK_DIVIDE:
    case TK_MODULO:
    case TK_POWER:
    case TK_BITWISE_AND:
    case TK_BITWISE_OR:
    case TK_BITWISE_XOR:
    case TK_LEFT_SHIFT:
    case TK_RIGHT_SHIFT:
    case TK_LOGICAL_AND:
    case TK_LOGICAL_OR:
    case TK_LOGICAL_XOR:
    case TK_EQUAL:
    case TK_NOT_EQUAL:
    case TK_LESS_THAN:
    case TK_LESS_THAN_EQUAL:
    case TK_GREATER_THAN:
    case TK_GREATER_THAN_EQUAL:
    case TK_RIGHT_PAREN:
    case TK_RIGHT_BRACKET:
    case TK_LEFT_BRACE:
    case TK_RIGHT_BRACE:
    case TK_COMMA:
    case TK_COLON:
    case TK_DOT:
    case TK_QUESTION:
    case TK_HASH:
    case TK_DOUBLE_HASH:
    case TK_DOLLAR:
    case TK_ASMPC:
    case TK_BACKSLASH:
    default:
        return expr_parse_primary(expr, cur_token);
    }
}

static bool expr_parse_power(Expr* expr, const Token** cur_token) {
    if (!expr_parse_unary(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL && (*cur_token)->type == TK_POWER) {
        *cur_token = (*cur_token)->next; // consume '**'

        // right-associative, recurse
        if (!expr_parse_power(expr, cur_token)) {
            return false;
        }

        expr_node_alloc(expr, OP_POWER);
    }

    return true;
}

static bool expr_parse_multiplication(Expr* expr, const Token** cur_token) {
    if (!expr_parse_power(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL) {
        if ((*cur_token)->type == TK_MULTIPLY) {
            *cur_token = (*cur_token)->next; // consume '*'

            if (!expr_parse_power(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_MULTIPLY);
            continue;
        }

        if ((*cur_token)->type == TK_DIVIDE) {
            *cur_token = (*cur_token)->next; // consume '/'

            if (!expr_parse_power(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_DIVIDE);
            continue;
        }

        if ((*cur_token)->type == TK_MODULO) {
            *cur_token = (*cur_token)->next; // consume '%'

            if (!expr_parse_power(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_MODULO);
            continue;
        }

        break; // no more multiplication operators
    }

    return true;
}

static bool expr_parse_addition(Expr* expr, const Token** cur_token) {
    if (!expr_parse_multiplication(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL) {
        if ((*cur_token)->type == TK_PLUS) {
            *cur_token = (*cur_token)->next; // consume '+'

            if (!expr_parse_multiplication(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_PLUS);
            continue;
        }

        if ((*cur_token)->type == TK_MINUS) {
            *cur_token = (*cur_token)->next; // consume '-'

            if (!expr_parse_multiplication(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_MINUS);
            continue;
        }

        break; // no more addition operators
    }

    return true;
}

static bool expr_parse_bitwise_shift(Expr* expr, const Token** cur_token) {
    if (!expr_parse_addition(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL) {
        if ((*cur_token)->type == TK_LEFT_SHIFT) {
            *cur_token = (*cur_token)->next; // consume '<<'

            if (!expr_parse_addition(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_LEFT_SHIFT);
            continue;
        }

        if ((*cur_token)->type == TK_RIGHT_SHIFT) {
            *cur_token = (*cur_token)->next; // consume '>>'

            if (!expr_parse_addition(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_RIGHT_SHIFT);
            continue;
        }

        break; // no more shift operators
    }

    return true;
}

static bool expr_parse_condition(Expr* expr, const Token** cur_token) {
    if (!expr_parse_bitwise_shift(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL) {
        if ((*cur_token)->type == TK_LESS_THAN) {
            *cur_token = (*cur_token)->next; // consume '<'

            if (!expr_parse_bitwise_shift(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_LESS_THAN);
            continue;
        }

        if ((*cur_token)->type == TK_LESS_THAN_EQUAL) {
            *cur_token = (*cur_token)->next; // consume '<='

            if (!expr_parse_bitwise_shift(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_LESS_THAN_EQUAL);
            continue;
        }

        if ((*cur_token)->type == TK_EQUAL) {
            *cur_token = (*cur_token)->next; // consume '=='

            if (!expr_parse_bitwise_shift(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_EQUAL);
            continue;
        }

        if ((*cur_token)->type == TK_NOT_EQUAL) {
            *cur_token = (*cur_token)->next; // consume '!='

            if (!expr_parse_bitwise_shift(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_NOT_EQUAL);
            continue;
        }

        if ((*cur_token)->type == TK_GREATER_THAN) {
            *cur_token = (*cur_token)->next; // consume '>'

            if (!expr_parse_bitwise_shift(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_GREATER_THAN);
            continue;
        }

        if ((*cur_token)->type == TK_GREATER_THAN_EQUAL) {
            *cur_token = (*cur_token)->next; // consume '>='

            if (!expr_parse_bitwise_shift(expr, cur_token)) {
                return false;
            }

            expr_node_alloc(expr, OP_GREATER_THAN_EQUAL);
            continue;
        }

        break; // no more comparison operators
    }

    return true;
}

static bool expr_parse_bitwise_and(Expr* expr, const Token** cur_token) {
    if (!expr_parse_condition(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL && (*cur_token)->type == TK_BITWISE_AND) {
        *cur_token = (*cur_token)->next; // consume '&'

        if (!expr_parse_condition(expr, cur_token)) {
            return false;
        }

        expr_node_alloc(expr, OP_BITWISE_AND);
    }

    return true;
}

static bool expr_parse_bitwise_xor(Expr* expr, const Token** cur_token) {
    if (!expr_parse_bitwise_and(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL && (*cur_token)->type == TK_BITWISE_XOR) {
        *cur_token = (*cur_token)->next; // consume '^'

        if (!expr_parse_bitwise_and(expr, cur_token)) {
            return false;
        }

        expr_node_alloc(expr, OP_BITWISE_XOR);
    }

    return true;
}

static bool expr_parse_bitwise_or(Expr* expr, const Token** cur_token) {
    if (!expr_parse_bitwise_xor(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL && (*cur_token)->type == TK_BITWISE_OR) {
        *cur_token = (*cur_token)->next; // consume '|'

        if (!expr_parse_bitwise_xor(expr, cur_token)) {
            return false;
        }

        expr_node_alloc(expr, OP_BITWISE_OR);
    }

    return true;
}

static bool expr_parse_logical_and(Expr* expr, const Token** cur_token) {
    if (!expr_parse_bitwise_or(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL && (*cur_token)->type == TK_LOGICAL_AND) {
        *cur_token = (*cur_token)->next; // consume '&&'

        if (!expr_parse_bitwise_or(expr, cur_token)) {
            return false;
        }

        expr_node_alloc(expr, OP_LOGICAL_AND);
    }

    return true;
}

static bool expr_parse_logical_xor(Expr* expr, const Token** cur_token) {
    if (!expr_parse_logical_and(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL && (*cur_token)->type == TK_LOGICAL_XOR) {
        *cur_token = (*cur_token)->next; // consume '^^'

        if (!expr_parse_logical_and(expr, cur_token)) {
            return false;
        }

        expr_node_alloc(expr, OP_LOGICAL_XOR);
    }

    return true;
}

static bool expr_parse_logical_or(Expr* expr, const Token** cur_token) {
    if (!expr_parse_logical_xor(expr, cur_token)) {
        return false;
    }

    while (*cur_token != NULL && (*cur_token)->type == TK_LOGICAL_OR) {
        *cur_token = (*cur_token)->next; // consume '||'

        if (!expr_parse_logical_xor(expr, cur_token)) {
            return false;
        }

        expr_node_alloc(expr, OP_LOGICAL_OR);
    }

    return true;
}

static bool expr_parse_ternary(Expr* expr, const Token** cur_token) {
    if (!expr_parse_logical_or(expr, cur_token)) {
        return false;
    }

    if (*cur_token != NULL && (*cur_token)->type == TK_QUESTION) {
        const Token* question_token = *cur_token;
        *cur_token = (*cur_token)->next; // consume '?'
        if (!expr_parse_ternary(expr, cur_token)) {
            return false;
        }

        if (*cur_token == NULL || (*cur_token)->type != TK_COLON) {
            if (!expr->silent) {
                error_at_filename(question_token->filename, question_token->line_num,
                                  "Expected ':' in ternary expression");
            }
            return false;
        }

        *cur_token = (*cur_token)->next; // consume ':'
        if (!expr_parse_ternary(expr, cur_token)) {
            return false;
        }

        expr_node_alloc(expr, OP_TERNARY_CONDITIONAL);
    }

    return true;
}

bool expr_parse_tokens(Expr* expr, const Token** cur_token, bool silent) {
    const Token* head = *cur_token;
    expr->silent = silent;

    // get filename and line number from the first token
    if (head) {
        expr->filename = head->filename;
        expr->line_num = head->line_num;
    }
    else {
        expr->filename = NULL;
        expr->line_num = 0;
    }

    if (!expr_parse_ternary(expr, cur_token)) {
        return false;
    }

    // create expression text from tokens
    utstring_clear(expr->text);
    for (const Token* t = head; t != NULL && t != *cur_token; t = t->next) {
        if (t->type == TK_IDENT) {
            utstring_printf(expr->text, "%s", t->value.str_value);
        }
        else if(t->type == TK_INT) {
            utstring_printf(expr->text, "%d", t->value.int_value);
        }
        else if (t->type == TK_ASMPC) {
            utstring_printf(expr->text, "$");
        }
        else {
            const char* token_str = token_type_to_string(t->type);
            utstring_printf(expr->text, "%s", token_str);
        }

        if (utstring_body(expr->text)[utstring_len(expr->text) - 1] == '%') {
            utstring_printf(expr->text, " ");   // because "%10" means binary 2
        }
    }

    return true;
}

bool expr_parse_text(Expr* expr, const char* text, const char* error_filename,
                     int error_line_num) {
    // create a SourceLine for the text input
    SourceLine* line = xnew(SourceLine);
    line->text = xstrdup(text);
    line->filename = spool_add(error_filename);
    line->line_num = error_line_num;

    // create a list of SourceLine with a single line
    SourceLine* lines = NULL;
    DL_APPEND(lines, line);

    // scan the text into tokens
    Token* tokens = NULL;
    if (!scan_source(&tokens, lines)) {
        tokens_free_all(&tokens);
        source_lines_free_all(&lines);
        return false;
    }

    // parse the expression
    const Token* cur_token = tokens;
    bool result = expr_parse_tokens(expr, &cur_token, false);

    // check if there are any remaining tokens that were not consumed
    if (result && cur_token != NULL && cur_token->type != TK_EOL) {
        error_at_filename(error_filename, error_line_num,
                          "Unexpected token '%s'",
                          token_type_to_string(cur_token->type));
        result = false;
    }

    // cleanup
    tokens_free_all(&tokens);
    source_lines_free_all(&lines);

    return result;
}

//-----------------------------------------------------------------------------
// Evaluation functions
//-----------------------------------------------------------------------------
bool int_pow(int base, int exp, int* result,
             const char* error_filename, int error_line_num
            ) {
    if (exp < 0) {
        error_at_filename(error_filename, error_line_num,
                          "Negative exponent in integer is not defined");
        return false;
    }
    if (base == 0 && exp == 0) {
        error_at_filename(error_filename, error_line_num,
                          "Zero raised to the power of zero is not defined");
        return false;
    }

    int x = 1;
    while (exp > 0) {
        x *= base;
        exp--;
    }

    *result = x;
    return true;
}

bool int_divide(int a, int b, int* result,
                const char* error_filename, int error_line_num
               ) {
    if (b == 0) {
        error_at_filename(error_filename, error_line_num,
                          "Division by zero is not defined");
        return false;
    }

    *result = a / b;
    return true;
}

bool int_modulo(int a, int b, int* result,
                const char* error_filename, int error_line_num
               ) {
    if (b == 0) {
        error_at_filename(error_filename, error_line_num,
                          "Modulo by zero is not defined");
        return false;
    }

    *result = a % b;
    return true;
}


//-----------------------------------------------------------------------------
// Expression evaluation
//-----------------------------------------------------------------------------
bool expr_eval(const Expr* expr, ExprEvalContext* ctx, int* result) {
    int* stack = NULL;
    size_t stack_size = 0;
    size_t stack_capacity = 0;

#define PUSH(value) \
    do { \
        VECTOR_GROW(stack, stack_size + 1, stack_capacity, int); \
        stack[stack_size++] = (value); \
    } while (0)

    for (ExprNode* node = expr->rpn; node != NULL; node = node->next) {
        switch (node->op) {
        case OP_INT:
            PUSH(node->value.int_value);
            break;

        case OP_ASMPC: {
            int value = 0;
            switch (ctx->mode) {
            case EXPR_EVAL_CONST:
                error_at_filename(expr->filename, expr->line_num,
                                  "Assembler program counter ($) "
                                  "not constant");
                xfree(stack);
                return false;

            case EXPR_PROBE_CONST:
                xfree(stack);
                return false;

            case EXPR_EVAL_IF:
                error_at_filename(expr->filename, expr->line_num,
                                  "Assembler program counter ($) "
                                  "not constant");
                xfree(stack);
                return false;

            case EXPR_EVAL_REPT:
                error_at_filename(expr->filename, expr->line_num,
                                  "Assembler program counter ($) "
                                  "not constant");
                xfree(stack);
                return false;

            case EXPR_EVAL_ASSEMBLER:
                error_at_filename(expr->filename, expr->line_num,
                                  "Assembler program counter ($) "
                                  "not yet implemented");
                xfree(stack);
                return false;

            default:
                xassert(0);
            }

            PUSH(value);
            break;
        }
        case OP_IDENT: {
            int value = 0;
            switch (ctx->mode) {
            case EXPR_EVAL_CONST: {
                ConstSymbol* symbol = const_symbols_lookup(&ctx->symbols,
                                      node->value.symbol_name);
                if (symbol == NULL) {
                    error_at_filename(expr->filename, expr->line_num,
                                      "Undefined symbol '%s'",
                                      node->value.symbol_name);
                    xfree(stack);
                    return false;
                }
                else {
                    value = symbol->value;
                }

                PUSH(value);
                break;
            }

            case EXPR_PROBE_CONST:
                if (!expr_define_is_const(node->value.symbol_name, ctx->defines,
                                          &value)) {
                    xfree(stack);
                    return false;
                }

                PUSH(value);
                break;

            case EXPR_EVAL_IF: {
                Define* define = preproc_define_lookup(&ctx->defines,
                                                       node->value.symbol_name);
                // undefined symbols are treated as 0 in preprocessor expressions
                if (define == NULL) {
                    value = 0;
                }
                else if (!expr_define_is_const(node->value.symbol_name,
                                               ctx->defines, &value)) {
                    xfree(stack);
                    return false;
                }

                PUSH(value);
                break;
            }

            case EXPR_EVAL_REPT: {
                Define* define = preproc_define_lookup(&ctx->defines,
                                                       node->value.symbol_name);
                if (define == NULL) {
                    error_at_filename(expr->filename, expr->line_num,
                                      "Undefined symbol '%s'",
                                      node->value.symbol_name);
                    xfree(stack);
                    return false;
                }
                else if (!expr_define_is_const(node->value.symbol_name,
                                               ctx->defines, &value)) {
                    error_at_filename(expr->filename, expr->line_num,
                                      "Constant expression expected '%s'",
                                      node->value.symbol_name);
                    xfree(stack);
                    return false;
                }
                PUSH(value);
                break;
            }

            case EXPR_EVAL_ASSEMBLER: {
                error_at_filename(expr->filename, expr->line_num,
                                  "Symbol lookup not yet implemented '%s'",
                                  node->value.symbol_name);
                xfree(stack);
                return false;
            }
            default:
                xassert(0);
            }
            break;
        }
        case OP_UNARY_MINUS:
            xassert(stack_size >= 1);
            stack[stack_size - 1] = -stack[stack_size - 1];
            break;

        case OP_UNARY_NOT:
            xassert(stack_size >= 1);
            stack[stack_size - 1] = !stack[stack_size - 1];
            break;

        case OP_UNARY_BITWISE_NOT:
            xassert(stack_size >= 1);
            stack[stack_size - 1] = ~stack[stack_size - 1];
            break;

        case OP_POWER:
            xassert(stack_size >= 2);
            if (!int_pow(stack[stack_size - 2], stack[stack_size - 1],
                         &stack[stack_size - 2],
                         expr->filename, expr->line_num)) {
                xfree(stack);
                return false;
            }
            stack_size--;
            break;

        case OP_MULTIPLY:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] * stack[stack_size - 1];
            stack_size--;
            break;

        case OP_DIVIDE:
            xassert(stack_size >= 2);
            if (!int_divide(stack[stack_size - 2], stack[stack_size - 1],
                            &stack[stack_size - 2],
                            expr->filename, expr->line_num)) {
                xfree(stack);
                return false;
            }
            stack_size--;
            break;

        case OP_MODULO:
            xassert(stack_size >= 2);
            if (!int_modulo(stack[stack_size - 2], stack[stack_size - 1],
                            &stack[stack_size - 2],
                            expr->filename, expr->line_num)) {
                xfree(stack);
                return false;
            }
            stack_size--;
            break;

        case OP_PLUS:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] + stack[stack_size - 1];
            stack_size--;
            break;

        case OP_MINUS:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] - stack[stack_size - 1];
            stack_size--;
            break;

        case OP_LEFT_SHIFT:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] << stack[stack_size - 1];
            stack_size--;
            break;

        case OP_RIGHT_SHIFT:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] >> stack[stack_size - 1];
            stack_size--;
            break;

        case OP_BITWISE_AND:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] & stack[stack_size - 1];
            stack_size--;
            break;

        case OP_BITWISE_XOR:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] ^ stack[stack_size - 1];
            stack_size--;
            break;

        case OP_BITWISE_OR:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] | stack[stack_size - 1];
            stack_size--;
            break;

        case OP_LOGICAL_AND:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] && stack[stack_size - 1];
            stack_size--;
            break;

        case OP_LOGICAL_XOR:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                !!stack[stack_size - 2] != !!stack[stack_size - 1];
            stack_size--;
            break;

        case OP_LOGICAL_OR:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] || stack[stack_size - 1];
            stack_size--;
            break;

        case OP_EQUAL:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] == stack[stack_size - 1];
            stack_size--;
            break;

        case OP_NOT_EQUAL:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] != stack[stack_size - 1];
            stack_size--;
            break;

        case OP_LESS_THAN:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] < stack[stack_size - 1];
            stack_size--;
            break;

        case OP_LESS_THAN_EQUAL:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] <= stack[stack_size - 1];
            stack_size--;
            break;

        case OP_GREATER_THAN:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] > stack[stack_size - 1];
            stack_size--;
            break;

        case OP_GREATER_THAN_EQUAL:
            xassert(stack_size >= 2);
            stack[stack_size - 2] =
                stack[stack_size - 2] >= stack[stack_size - 1];
            stack_size--;
            break;

        case OP_TERNARY_CONDITIONAL:
            xassert(stack_size >= 3);
            stack[stack_size - 3] = stack[stack_size - 3] ?
                                    stack[stack_size - 2] :
                                    stack[stack_size - 1];
            stack_size -= 2;
            break;

        default:
            xassert(0);
        }
    }

#undef PUSH

    xassert(stack_size == 1);
    *result = stack[0];
    xfree(stack);
    return true;
}

bool expr_eval_const(const Expr* expr, ConstSymbol* symbols,
                     int* result) {
    ExprEvalContext ctx = { 0 };
    ctx.mode = EXPR_EVAL_CONST;
    ctx.symbols = symbols;
    return expr_eval(expr, &ctx, result);
}

bool expr_probe_const(const Expr* expr, Define* defines, int* result) {
    ExprEvalContext ctx = { 0 };
    ctx.mode = EXPR_PROBE_CONST;
    ctx.defines = defines;
    return expr_eval(expr, &ctx, result);
}

bool expr_tokens_is_const(const Token* tokens, Define* defines, int* result) {
    // parse the expression text of the define into an Expr
    Expr* expr = expr_new();
    const Token* p = tokens;
    if (!expr_parse_tokens(expr, &p, true)) {
        expr_free(expr);
        return false;
    }

    // check if parse consumed all tokens
    if (p != NULL && p->type != TK_EOL) {
        expr_free(expr);
        return false;
    }

    // probe the expression to see if it can be evaluated as a constant
    if (!expr_probe_const(expr, defines, result)) {
        expr_free(expr);
        return false;
    }

    expr_free(expr);
    return true;
}

bool expr_tokens_if_expr(const Token* tokens, Define* defines, int* result) {
    // parse the expression text of the IF argument into an Expr
    Expr* expr = expr_new();
    const Token* p = tokens;
    if (!expr_parse_tokens(expr, &p, false)) {
        // error already reported
        expr_free(expr);
        return false;
    }

    // check if parse consumed all tokens
    if (p != NULL && p->type != TK_EOL) {
        error_at_token(tokens, "Unexpected token '%s' in expression",
                       p->text);
        expr_free(expr);
        return false;
    }

    // evaluate the expression
    ExprEvalContext ctx = { 0 };
    ctx.mode = EXPR_EVAL_IF;
    ctx.defines = defines;
    if (!expr_eval(expr, &ctx, result)) {
        // error already reported
        expr_free(expr);
        return false;
    }

    expr_free(expr);
    return true;
}

bool expr_tokens_rept_expr(const Token* tokens, Define* defines, int* result) {
    // parse the expression text of the REPT argument into an Expr
    Expr* expr = expr_new();
    const Token* p = tokens;
    if (!expr_parse_tokens(expr, &p, false)) {
        // error already reported
        expr_free(expr);
        return false;
    }

    // check if parse consumed all tokens
    if (p != NULL && p->type != TK_EOL) {
        error_at_token(tokens, "Unexpected token '%s' in expression",
                       p->text);
        expr_free(expr);
        return false;
    }

    // evaluate the expression
    ExprEvalContext ctx = { 0 };
    ctx.mode = EXPR_EVAL_REPT;
    ctx.defines = defines;
    if (!expr_eval(expr, &ctx, result)) {
        // error already reported
        expr_free(expr);
        return false;
    }

    expr_free(expr);
    return true;
}

bool expr_define_is_const(const char* name, Define* defines,
                          int* result) {
    Define* define = preproc_define_lookup(&defines, name);
    if (define == NULL || define->probing) {
        return false;
    }

    define->probing = true;
    bool is_const = expr_tokens_is_const(define->tokens, defines, result);
    define->probing = false;
    return is_const;
}
