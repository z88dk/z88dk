//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include <stdbool.h>
#include <stdio.h>

typedef struct file_entry_t {
    const char* filename;       // stored in string pool
    struct file_entry_t* next, * prev;   // linked list
} FileEntry;

typedef struct options_t {
    bool verbose;
    bool ucase_ident;
    bool raw_strings;
    bool swap_ixiy;
    int dump_level;

    FileEntry* files;
} Options;

extern Options g_options;

bool parse_args(int argc, char* argv[]);
void dump_args(FILE* fp);
