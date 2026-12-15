//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "module.h"
#include "utils.h"

#if 0
Module* module_new(const char* name,
                   const char* src_filename, const char* obj_filename
                  ) {
    Module* mod = xnew(Module);
    mod->name = spool_add(name);
    mod->src_filename = spool_add(src_filename);
    mod->obj_filename = spool_add(obj_filename);
    return mod;
}

void module_free(Module* module) {
    xfree(module);
}
#endif
