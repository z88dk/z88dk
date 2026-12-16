//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

// CPUs
typedef enum {
    CPU_none = 0,
#define X(id, name) CPU_##name = id,
#include "cpu.def"
#undef X
} CpuType;

#define DEFAULT_CPU_TYPE CPU_z80

typedef struct DefineEntry {
    const char* define;         // define, in string pool
    struct DefineEntry* next, *prev;    // linked list
} DefineEntry;

DefineEntry* define_entry_new(const char* define);
void define_entry_free(DefineEntry* entry);
void define_entries_free_all(DefineEntry** head);

CpuType cpu_type_lookup(const char* name);
const char* cpu_type_to_string(CpuType cpu);
const char* all_cpu_types(void);

DefineEntry* all_cpu_defines(void);
DefineEntry* cpu_defines(CpuType cpu_type);
