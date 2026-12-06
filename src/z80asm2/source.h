//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include <stdbool.h>
#include <stdio.h>

typedef struct token_t Token;

typedef struct source_line_t {
    char* text;
    const char* filename;
    int line_num;
    struct source_line_t* next, * prev; // linked list
} SourceLine;

SourceLine* source_line_new(const char* text, const char* filename,
                            int line_num);
void source_line_free(SourceLine* line);
void source_lines_free_all(SourceLine** head);

// read source file, consume either CR or LF or CRLF as line endings
// do backslash line continuation
// return linked list of lines, NULL if file is empty or error
// return false on error
bool read_source_file(SourceLine** head, const char* filename);

void source_line_dump(const SourceLine* line, FILE* fp);
void source_lines_dump(const SourceLine* head, FILE* fp);
