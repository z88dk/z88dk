//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "const_symbols.h"
#include <stdbool.h>
#include <stdio.h>
#include "cpu.h"
#include "float.h"

#define MAX_SOURCE_FILE_PATH 1024

typedef struct FileEntry {
    const char* filename;       // stored in string pool
    struct FileEntry* next, * prev;   // linked list
} FileEntry;

typedef struct Options {
    bool verbose;               // -v option
    bool ucase_ident;           // -ucase option
    bool raw_strings;           // -raw-strings option
    bool swap_ixiy;             // -IXIY option
    int dump_level;             // -d option
    CpuType cpu_type;           // -m option
    FloatType float_type;       // -float option
    ConstSymbol* const_symbols; // -D option defines, -m option, -float option
    FileEntry* includes;        // -I option include directories

    FileEntry* files;           // command line files and expansion of @lists
} Options;

extern Options g_options;

void init_options(void);
bool parse_args(int argc, char* argv[]);
void dump_args(void);
