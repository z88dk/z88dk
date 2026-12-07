//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "uthash.h"

typedef struct const_symbol_t {
    const char* name;           // stored in string pool
    const char* filename;       // stored in string pool
    int line_num;
    int value;
    UT_hash_handle hh;          // makes this structure hashable
} ConstSymbol;

void const_symbols_free_all(ConstSymbol** head);

void const_symbols_add(ConstSymbol** head, const char* name, int value,
                       const char* filename, int line_num);
void const_symbols_replace(ConstSymbol** head, const char* name, int value,
                           const char* filename, int line_num);
const ConstSymbol* const_symbols_lookup(const ConstSymbol* const* head,
                                        const char* name);
