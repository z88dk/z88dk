//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "expr.h"
#include "model.h"
#include "utils.h"
#include "utlist.h"

//-----------------------------------------------------------------------------

#if 0
Module* module_new(const char* name, const char* filename) {
    Module* mod = xnew(Module);
    mod->name = spool_add(name);
    mod->filename = spool_add(filename);
    return mod;
}

void module_free(Module* mod) {
    stmts_free_all(&mod->stmts);
    xfree(mod);
}

void module_dump(Module* mod) {
    printf("Module: %s\n", mod->name);
    printf("  Filename: %s\n", mod->filename);
    stmts_dump(&mod->stmts);
}
#endif
