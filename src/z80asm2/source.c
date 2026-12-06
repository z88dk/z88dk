//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "errors.h"
#include "source.h"
#include "utils.h"
#include "utlist.h"
#include "utstring.h"
#include <stdbool.h>
#include <stdio.h>

//-----------------------------------------------------------------------------
// Source Line
//-----------------------------------------------------------------------------
SourceLine* source_line_new(const char* text, const char* filename,
                            int line_num) {
    SourceLine* line = xnew(SourceLine);
    line->text = xstrdup(text);
    line->filename = spool_add(filename);
    line->line_num = line_num;
    return line;
}

void source_line_free(SourceLine* line) {
    xfree(line->text);
    xfree(line);
}

void source_lines_free_all(SourceLine** head) {
    SourceLine* line, * tmp;
    DL_FOREACH_SAFE(*head, line, tmp) {
        DL_DELETE(*head, line);
        source_line_free(line);
    }
}

//-----------------------------------------------------------------------------
// Read source file
//-----------------------------------------------------------------------------
static bool read_line(FILE* fp, UT_string* line_buf) {
    int c;
    while ((c = fgetc(fp)) != EOF) {
        if (c == '\r') {
            // consume LF if present
            int next_c = fgetc(fp);
            if (next_c != '\n' && next_c != EOF) {
                ungetc(next_c, fp);
            }
            break;
        }
        else if (c == '\n') {
            break;
        }
        else {
            utstring_bincpy(line_buf, &c, 1);
        }
    }

    return utstring_len(line_buf) > 0 || c != EOF;
}

bool read_source_file(SourceLine** head, const char* filename) {
    *head = NULL;

    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        error("Cannot open source file '%s'", filename);
        return false;
    }

    UT_string* line_buf = NULL;
    utstring_new(line_buf);
    int line_num = 0;
    while (read_line(fp, line_buf)) {
        line_num++;
        int start_line_num = line_num;

        // handle backslash line continuation
        while (utstring_len(line_buf) > 0 &&
                utstring_body(line_buf)[utstring_len(line_buf) - 1] == '\\'
              ) {
            utstring_body(line_buf)[utstring_len(line_buf) - 1] =
                ' '; // replace backslash with space
            if (!read_line(fp, line_buf)) {
                break;
            }
            line_num++;
        }

        SourceLine* line = source_line_new(utstring_body(line_buf), filename,
                                           start_line_num);
        DL_APPEND(*head, line);

        utstring_clear(line_buf);
    }

    utstring_free(line_buf);
    return true;
}

//-----------------------------------------------------------------------------
// Dump
//-----------------------------------------------------------------------------
void source_line_dump(const SourceLine* line, FILE* fp) {
    if (!line || !fp) {
        return;
    }

    fprintf(fp, "%s:%d: %s\n", line->filename, line->line_num, line->text);
}

void source_lines_dump(const SourceLine* head, FILE* fp) {
    if (!fp) {
        return;
    }

    const SourceLine* line;
    DL_FOREACH(head, line) {
        source_line_dump(line, fp);
    }
}
