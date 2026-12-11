//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "lexer.h"
#include "source.h"

typedef struct ErrorState {
    int count;
} ErrorState;

extern ErrorState g_errors;

void error_at_line(const SourceLine* line,
                   const char* fmt, ...);
void error_at_token(const Token* token,
                    const char* fmt, ...);
void error_at_filename(const char* filename, int line_num,
                       const char* fmt, ...);
void error(const char* fmt, ...);

void warning_at_line(const SourceLine* line,
                     const char* fmt, ...);
void warning_at_token(const Token* token,
                      const char* fmt, ...);
void warning_at_filename(const char* filename, int line_num,
                         const char* fmt, ...);
void warning(const char* fmt, ...);
