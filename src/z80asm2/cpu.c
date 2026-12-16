//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "cpu.h"
#include "uthash.h"
#include "utils.h"
#include "utlist.h"
#include "utstring.h"
#include <stdlib.h>
#include <string.h>

//-----------------------------------------------------------------------------
// define entry
//-----------------------------------------------------------------------------
DefineEntry* define_entry_new(const char* define) {
    DefineEntry* entry = xnew(DefineEntry);
    entry->define = spool_add(define);
    return entry;
}

void define_entry_free(DefineEntry* entry) {
    xfree(entry);
}

void define_entries_free_all(DefineEntry** head) {
    DefineEntry* entry, *tmp;
    DL_FOREACH_SAFE(*head, entry, tmp) {
        DL_DELETE(*head, entry);
        define_entry_free(entry);
    }
}

//-----------------------------------------------------------------------------
// CPU entry
//-----------------------------------------------------------------------------
typedef struct CpuTypeEntry {
    const char* name;           // stored in string pool
    CpuType cpu_type;
    UT_hash_handle hh;          // makes this structure hashable
} CpuTypeEntry;

static CpuTypeEntry* cpu_type_table = NULL;

//-----------------------------------------------------------------------------
// CPU entries table
//-----------------------------------------------------------------------------
static int by_name(const CpuTypeEntry* a, const CpuTypeEntry* b) {
    return strcmp(a->name, b->name);
}

static void cpu_type_table_free(void) {
    CpuTypeEntry* entry, * tmp;
    HASH_ITER(hh, cpu_type_table, entry, tmp) {
        HASH_DEL(cpu_type_table, entry);
        xfree(entry);
    }
}

static void cpu_type_table_init(void) {
    if (!cpu_type_table) {
        // Initialize the hash table with CPU types from cpu.def
#define  X(id, name_) \
        { \
            CpuTypeEntry* entry = xnew(CpuTypeEntry); \
            entry->name = spool_add(#name_); \
            entry->cpu_type = CPU_##name_; \
            HASH_ADD_STR(cpu_type_table, name, entry); \
        }
#include "cpu.def"
#undef X

        HASH_SORT(cpu_type_table, by_name);
        atexit(cpu_type_table_free);
    }
}

//-----------------------------------------------------------------------------
// CPU lookups
//-----------------------------------------------------------------------------
CpuType cpu_type_lookup(const char* name) {
    cpu_type_table_init();

    CpuTypeEntry* entry;
    HASH_FIND_STR(cpu_type_table, name, entry);
    return entry ? entry->cpu_type : CPU_none;
}

const char* cpu_type_to_string(CpuType cpu) {
    switch (cpu) {
#define X(id, name) case CPU_##name: return #name;
#include "cpu.def"
#undef X
    case CPU_none:
    default:
        return "none";
    }
}

const char* all_cpu_types(void) {
    static const char* cpu_types = NULL;
    if (!cpu_types) {
        cpu_type_table_init();

        UT_string* str;
        utstring_new(str);
        CpuTypeEntry* entry, * tmp;
        HASH_ITER(hh, cpu_type_table, entry, tmp) {
            if (utstring_len(str) > 0) {
                utstring_printf(str, ", ");
            }
            utstring_printf(str, "%s", entry->name);
        }
        cpu_types = spool_add(utstring_body(str));
    }

    return cpu_types;
}

DefineEntry* all_cpu_defines(void) {
    DefineEntry* defines = NULL;
#define X(cpu, define) { \
        DefineEntry* entry = define_entry_new(#define); \
        DL_APPEND(defines, entry); \
    }
#include "cpu_defines.def"
#undef X
    return defines;
}

DefineEntry* cpu_defines(CpuType cpu_type) {
    DefineEntry* defines = NULL;
#define X(cpu, define) { \
        if (cpu_type == CPU_##cpu) { \
            DefineEntry* entry = define_entry_new(#define); \
            DL_APPEND(defines, entry); \
        } \
    }
#include "cpu_defines.def"
#undef X
    return defines;
}
