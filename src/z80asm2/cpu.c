//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "cpu.h"
#include "uthash.h"
#include "utils.h"
#include "utstring.h"
#include <string.h>
#include <stdlib.h>

typedef struct CpuTypeEntry {
    const char* name;           // stored in string pool
    CpuType cpu_type;
    UT_hash_handle hh;          // makes this structure hashable
} CpuTypeEntry;

static CpuTypeEntry* cpu_type_table = NULL;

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
