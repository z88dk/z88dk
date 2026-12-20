//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "const_symbols.h"
#include "cpu.h"
#include "float.h"
#include "options.h"

//-----------------------------------------------------------------------------
typedef struct Section {
    const char* name;               // section name, in string pool
    struct Section* next, * prev;   // linked list of sections
} Section;

Section* section_new(const char* name);
void section_free(Section* section);
void section_dump(Section* section);

void sections_free_all(Section** head);
void sections_dump_all(Section** head);

//-----------------------------------------------------------------------------
typedef struct Module {
    const char* name;               // module name, in string pool
    const char* src_filename;       // source file, in string pool
    const char* obj_filename;       // object file, in string pool
    Section* sections;              // linked list of sections
    Section* cur_section;           // current section
} Module;

Module* module_new(const char* name,
                   const char* src_filename, const char* obj_filename);
void module_free(Module* mod);
void module_dump(Module* mod);
Section* module_get_section(Module* mod, const char* name);

//-----------------------------------------------------------------------------
bool assemble_file(const char* src_filename, const char* obj_filename,
                   CpuType cpu_type, FloatType float_type,
                   ConstSymbol* const_symbols,
                   FileEntry* includes,
                   Module** module_out);

