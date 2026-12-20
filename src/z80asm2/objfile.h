//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

// Object range type
typedef enum {
#define X(id, name, size) name = id,
#include "obj_range_type.def"
#undef X
} ObjRangeType;

const char* obj_range_type_to_string(ObjRangeType type);
int obj_range_type_size(ObjRangeType type);

// Object symbol type
typedef enum {
#define X(id, name) name = id,
#include "obj_symbol_type.def"
#undef X
} ObjSymbolType;

const char* obj_symbol_type_to_string(ObjSymbolType type);

// Object symbol scope
typedef enum {
#define X(id, name) name = id,
#include "obj_symbol_scope.def"
#undef X
} ObjSymbolScope;

const char* obj_symbol_scope_to_string(ObjSymbolScope type);
