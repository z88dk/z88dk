//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

typedef struct {
    int count;
    const char* filename;
    int line_num;
} ErrorState;

extern ErrorState g_errors;

void error_at(const char* fmt, ...);
void error(const char* fmt, ...);

void warning_at(const char* fmt, ...);
void warning(const char* fmt, ...);
