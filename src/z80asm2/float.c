//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "errors.h"
#include "float.h"
#include "uthash.h"
#include "utils.h"
#include "utlist.h"
#include "utstring.h"
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

typedef struct FloatTypeEntry {
    const char* name;           // stored in string pool
    FloatType float_type;
    UT_hash_handle hh;          // makes this structure hashable
} FloatTypeEntry;

static FloatTypeEntry* float_type_table = NULL;

static int by_name(const FloatTypeEntry* a, const FloatTypeEntry* b) {
    return strcmp(a->name, b->name);
}

static void float_type_table_free(void) {
    FloatTypeEntry* entry, * tmp;
    HASH_ITER(hh, float_type_table, entry, tmp) {
        HASH_DEL(float_type_table, entry);
        xfree(entry);
    }
}

static void float_type_table_init(void) {
    if (!float_type_table) {
        // Initialize the hash table with float types from float.def
#define  X(name_) \
        { \
            FloatTypeEntry* entry = xnew(FloatTypeEntry); \
            entry->name = spool_add(#name_); \
            entry->float_type = FLOAT_##name_; \
            HASH_ADD_STR(float_type_table, name, entry); \
        }
#include "float.def"
#undef X

        HASH_SORT(float_type_table, by_name);
        atexit(float_type_table_free);
    }
}

FloatType float_type_lookup(const char* name) {
    float_type_table_init();

    FloatTypeEntry* entry;
    HASH_FIND_STR(float_type_table, name, entry);
    return entry ? entry->float_type : FLOAT_none;
}

const char* float_type_to_string(FloatType float_type) {
    switch (float_type) {
#define X(name) case FLOAT_##name: return #name;
#include "float.def"
#undef X
    case FLOAT_none:
    default:
        return "none";
    }
}

const char* all_float_types(void) {
    static const char* float_types = NULL;
    if (!float_types) {
        float_type_table_init();

        UT_string* str;
        utstring_new(str);
        FloatTypeEntry* entry, * tmp;
        HASH_ITER(hh, float_type_table, entry, tmp) {
            if (utstring_len(str) > 0) {
                utstring_printf(str, ", ");
            }
            utstring_printf(str, "%s", entry->name);
        }
        float_types = spool_add(utstring_body(str));
    }

    return float_types;
}

//-----------------------------------------------------------------------------

typedef struct FloatFunction {
    double (*unary)(double);
    double (*binary)(double, double);
    double (*ternary)(double, double, double);
} FloatFunction;

static bool float_lookup_function(Keyword keyword, FloatFunction* function) {
    switch ((int)keyword) {
    case KW_ACOS:
        function->unary = acos;
        return true;
    case KW_ACOSH:
        function->unary = acosh;
        return true;
    case KW_ASIN:
        function->unary = asin;
        return true;
    case KW_ASINH:
        function->unary = asinh;
        return true;
    case KW_ATAN:
        function->unary = atan;
        return true;
    case KW_ATANH:
        function->unary = atanh;
        return true;
    case KW_CBRT:
        function->unary = cbrt;
        return true;
    case KW_CEIL:
        function->unary = ceil;
        return true;
    case KW_COS:
        function->unary = cos;
        return true;
    case KW_COSH:
        function->unary = cosh;
        return true;
    case KW_ERF:
        function->unary = erf;
        return true;
    case KW_ERFC:
        function->unary = erfc;
        return true;
    case KW_EXP:
        function->unary = exp;
        return true;
    case KW_EXP2:
        function->unary = exp2;
        return true;
    case KW_EXPM1:
        function->unary = expm1;
        return true;
    case KW_FABS:
        function->unary = fabs;
        return true;
    case KW_FLOOR:
        function->unary = floor;
        return true;
    case KW_LGAMMA:
        function->unary = lgamma;
        return true;
    case KW_LOG:
        function->unary = log;
        return true;
    case KW_LOG10:
        function->unary = log10;
        return true;
    case KW_LOG1P:
        function->unary = log1p;
        return true;
    case KW_LOG2:
        function->unary = log2;
        return true;
    case KW_LOGB:
        function->unary = logb;
        return true;
    case KW_NEARBYINT:
        function->unary = nearbyint;
        return true;
    case KW_RINT:
        function->unary = rint;
        return true;
    case KW_ROUND:
        function->unary = round;
        return true;
    case KW_SIN:
        function->unary = sin;
        return true;
    case KW_SINH:
        function->unary = sinh;
        return true;
    case KW_SQRT:
        function->unary = sqrt;
        return true;
    case KW_TAN:
        function->unary = tan;
        return true;
    case KW_TANH:
        function->unary = tanh;
        return true;
    case KW_TGAMMA:
        function->unary = tgamma;
        return true;
    case KW_TRUNC:
        function->unary = trunc;
        return true;
    case KW_ATAN2:
        function->binary = atan2;
        return true;
    case KW_COPYSIGN:
        function->binary = copysign;
        return true;
    case KW_FDIM:
        function->binary = fdim;
        return true;
    case KW_FMAX:
        function->binary = fmax;
        return true;
    case KW_FMIN:
        function->binary = fmin;
        return true;
    case KW_FMOD:
        function->binary = fmod;
        return true;
    case KW_HYPOT:
        function->binary = hypot;
        return true;
    case KW_NEXTAFTER:
        function->binary = nextafter;
        return true;
    case KW_POW:
        function->binary = pow;
        return true;
    case KW_REMAINDER:
        function->binary = remainder;
        return true;
    case KW_FMA:
        function->ternary = fma;
        return true;
    default:
        return false;
    }
}

static bool float_parse_expr(Token** cursor, double* result);

static bool float_check_result(const Token* token, double result) {
    if (errno != 0) {
        error_at_token(token, "Floating-point evaluation error: %s", strerror(errno));
        return false;
    }
    if (!isfinite(result)) {
        error_at_token(token, "Floating-point result is not finite");
        return false;
    }
    return true;
}

static bool float_expect(Token** cursor, TokenType type, const Token* context) {
    if (!*cursor || (*cursor)->type != type) {
        error_at_token(*cursor ? *cursor : context,
                       "Expected '%s' in floating-point expression",
                       token_type_to_string(type));
        return false;
    }
    *cursor = (*cursor)->next;
    return true;
}

static bool float_parse_primary(Token** cursor, double* result) {
    Token* token = *cursor;
    if (!token) {
        error("Expected a floating-point expression");
        return false;
    }
    if (token->type == TK_INT || token->type == TK_FLOAT) {
        *result = token->type == TK_INT ?
                  (double)token->value.int_value : token->value.float_value;
        *cursor = token->next;
        return float_check_result(token, *result);
    }
    if (token->type == TK_LEFT_PAREN) {
        *cursor = token->next;
        return float_parse_expr(cursor, result) &&
               float_expect(cursor, TK_RIGHT_PAREN, token);
    }
    if (token->type == TK_IDENT) {
        if (token->keyword == KW_E || token->keyword == KW_PI) {
            *result = token->keyword == KW_E ?
                      2.71828182845904523536 : 3.14159265358979323846;
            *cursor = token->next;
            return true;
        }
        FloatFunction function = { 0 };
        if (float_lookup_function(token->keyword, &function)) {
            *cursor = token->next;
            if (!float_expect(cursor, TK_LEFT_PAREN, token)) {
                return false;
            }
            double args[3];
            int arity = function.unary ? 1 : function.binary ? 2 : 3;
            for (int arg = 0; arg < arity; arg++) {
                if (arg && !float_expect(cursor, TK_COMMA, token)) {
                    return false;
                }
                if (!float_parse_expr(cursor, &args[arg])) {
                    return false;
                }
            }
            if (!float_expect(cursor, TK_RIGHT_PAREN, token)) {
                return false;
            }
            errno = 0;
            if (function.unary) {
                *result = function.unary(args[0]);
            }
            else if (function.binary) {
                *result = function.binary(args[0], args[1]);
            }
            else {
                *result = function.ternary(args[0], args[1], args[2]);
            }
            return float_check_result(token, *result);
        }
    }
    error_at_token(token, "Expected a floating-point expression");
    return false;
}

static bool float_parse_unary(Token** cursor, double* result) {
    Token* token = *cursor;
    if (token && (token->type == TK_PLUS || token->type == TK_MINUS)) {
        *cursor = token->next;
        if (!float_parse_unary(cursor, result)) {
            return false;
        }
        if (token->type == TK_MINUS) {
            *result = -*result;
        }
        return true;
    }
    return float_parse_primary(cursor, result);
}

static bool float_parse_power(Token** cursor, double* result) {
    if (!float_parse_unary(cursor, result)) {
        return false;
    }
    Token* token = *cursor;
    if (token && token->type == TK_POWER) {
        *cursor = token->next;
        double rhs;
        if (!float_parse_power(cursor, &rhs)) {
            return false;
        }
        errno = 0;
        *result = pow(*result, rhs);
        return float_check_result(token, *result);
    }
    return true;
}

static bool float_parse_product(Token** cursor, double* result) {
    if (!float_parse_power(cursor, result)) {
        return false;
    }
    while (*cursor && ((*cursor)->type == TK_MULTIPLY
                       || (*cursor)->type == TK_DIVIDE)) {
        Token* token = *cursor;
        *cursor = token->next;
        double rhs;
        if (!float_parse_power(cursor, &rhs)) {
            return false;
        }
        if (token->type == TK_DIVIDE && rhs == 0.0) {
            error_at_token(token, "Division by zero in floating-point expression");
            return false;
        }
        errno = 0;
        *result = token->type == TK_MULTIPLY ? *result * rhs : *result / rhs;
        if (!float_check_result(token, *result)) {
            return false;
        }
    }
    return true;
}

static bool float_parse_expr(Token** cursor, double* result) {
    if (!float_parse_product(cursor, result)) {
        return false;
    }
    while (*cursor && ((*cursor)->type == TK_PLUS || (*cursor)->type == TK_MINUS)) {
        Token* token = *cursor;
        *cursor = token->next;
        double rhs;
        if (!float_parse_product(cursor, &rhs)) {
            return false;
        }
        errno = 0;
        *result = token->type == TK_PLUS ? *result + rhs : *result - rhs;
        if (!float_check_result(token, *result)) {
            return false;
        }
    }
    return true;
}

bool parse_eval_float(Token** cursor, double* result) {
    errno = 0;
    return float_parse_expr(cursor, result);
}

//-----------------------------------------------------------------------------

DefineEntry* all_float_defines(void) {
    DefineEntry* defines = NULL;
#define X(float_type) { \
        DefineEntry* entry = define_entry_new("__FLOAT_" #float_type "__"); \
        DL_APPEND(defines, entry); \
    }
#include "float.def"
#undef X
    return defines;
}

DefineEntry* float_defines(FloatType float_type) {
    DefineEntry* defines = NULL;
#define X(float_type_) { \
        if (float_type == FLOAT_##float_type_) { \
            DefineEntry* entry = define_entry_new("__FLOAT_" #float_type_ "__"); \
            DL_APPEND(defines, entry); \
        } \
    }
#include "float.def"
#undef X
    return defines;
}
