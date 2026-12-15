//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#if 0

typedef struct Section {
    const char* name;               // section name, in string pool
    struct Section* next, * prev;   // linked list of sections
} Section;

typedef struct Module {
    const char* name;               // module name, in string pool
    const char* src_filename;       // source file, in string pool
    const char* obj_filename;       // object file, in string pool
} Module;

Module* module_new(const char* name,
                   const char* src_filename, const char* obj_filename);
void module_free(Module* module);

#endif
