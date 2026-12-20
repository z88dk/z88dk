//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "objfile.h"
#include <stdlib.h>

const char* obj_range_type_to_string(ObjRangeType type) {
    static const char* names[] = {
#define X(id, name, size)   [id] = #name,
#include "obj_range_type.def"
#undef X
    };
    return type >= 0 &&
           (size_t)type < sizeof(names) / sizeof(names[0]) ?
           names[type] : "RANGE_UNKNOWN";
}

int obj_range_type_size(ObjRangeType type) {
    static const int sizes[] = {
#define X(id, name, size)   [id] = size,
#include "obj_range_type.def"
#undef X
    };
    return type >= 0 &&
           (size_t)type < sizeof(sizes) / sizeof(sizes[0]) ?
           sizes[type] : 0;
}

const char* obj_symbol_type_to_string(ObjSymbolType type) {
    static const char* names[] = {
#define X(id, name)   [id] = #name,
#include "obj_symbol_type.def"
#undef X
    };
    return type >= 0 &&
           (size_t)type < sizeof(names) / sizeof(names[0]) ?
           names[type] : "TYPE_UNKNOWN";
}

const char* obj_symbol_scope_to_string(ObjSymbolScope type) {
    static const char* names[] = {
#define X(id, name)   [id] = #name,
#include "obj_symbol_scope.def"
#undef X
    };
    return type >= 0 &&
           (size_t)type < sizeof(names) / sizeof(names[0]) ?
           names[type] : "SCOPE_UNKNOWN";
}
