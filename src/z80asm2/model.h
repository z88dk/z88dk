//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#if 0
// parent object
typedef struct Module {
    const char* name;           // module name, stored in string pool
    const char* filename;       // source file, stored in string pool
    Stmt* stmts;                // linked list of statements
} Module;

Module* module_new(const char* name, const char* filename);
void module_free(Module* mod);
void module_dump(Module* mod);

#endif
