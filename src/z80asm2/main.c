//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "errors.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char* argv[]) {
    save_progname(argv[0]);     // TODO: call basename() to strip path from argv[0]

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <source_file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    for (int i = 1; i < argc; i++) {
        const char* filename = argv[i];
        SourceLine* lines = NULL;
        if (!read_source_file(&lines, filename)) {
            error("Failed to read source file: %s\n", filename);
            return EXIT_FAILURE;
        }

        printf("Read source file: %s\n", filename);
        source_lines_dump(lines, stdout);
        source_lines_free_all(&lines);
    }

    return g_errors.count ? EXIT_FAILURE : EXIT_SUCCESS;
}
