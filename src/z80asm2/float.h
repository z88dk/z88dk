//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "cpu.h" // for DefineEntry
#include "lexer.h"

// Float types
typedef enum {
    FLOAT_none = 0,
#define X(name) FLOAT_##name,
#include "float.def"
#undef X
} FloatType;

#define DEFAULT_FLOAT_TYPE FLOAT_genmath

FloatType float_type_lookup(const char* name);
const char* float_type_to_string(FloatType float_type);
const char* all_float_types(void);

// On success, the cursor points to the first unused token.
// Power associates right. Unary signs bind more tightly, as in integer expressions.
// Functions accept scalar arguments. E and PI are constants.
bool parse_eval_float(Token** cursor, double* result);

DefineEntry* all_float_defines(void);
DefineEntry* float_defines(FloatType float_type);
