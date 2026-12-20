//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "asm.h"
#include "errors.h"
#include "lexer.h"
#include "options.h"
#include "parser.h"
#include "preproc.h"
#include "source.h"
#include "utils.h"
#include "utlist.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char* argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    init_options();
    if (!parse_args(argc, argv)) {
        return EXIT_FAILURE;
    }

    // check if there are input files
    if (g_options.files == NULL) {
        error("No input files");
        return EXIT_FAILURE;
    }

    // dump command line arguments
    if (g_options.dump_level == 1) {
        dump_args();
        return EXIT_SUCCESS;
    }

    // dump source content
    if (g_options.dump_level == 2) {
        FileEntry* entry = NULL;
        DL_FOREACH(g_options.files, entry) {
            SourceLine* lines = NULL;
            if (!read_source_file(&lines, entry->filename)) {
                return EXIT_FAILURE;
            }

            printf("Read source file: %s\n", entry->filename);
            source_lines_dump(lines);
            source_lines_free_all(&lines);
        }
        return EXIT_SUCCESS;
    }

    // scan the source files
    if (g_options.dump_level == 3) {
        FileEntry* entry = NULL;
        DL_FOREACH(g_options.files, entry) {
            SourceLine* lines = NULL;
            if (!read_source_file(&lines, entry->filename)) {
                return EXIT_FAILURE;
            }

            Token* tokens = NULL;
            if (!scan_source(&tokens, lines)) {
                return EXIT_FAILURE;
            }

            printf("Scan source file: %s\n", entry->filename);
            tokens_dump(tokens);
            tokens_free_all(&tokens);
            source_lines_free_all(&lines);
        }
        return EXIT_SUCCESS;
    }

    // preprocess the source files
    if (g_options.dump_level == 4) {
        FileEntry* entry = NULL;
        DL_FOREACH(g_options.files, entry) {
            printf("Preprocess source file: %s\n", entry->filename);
            preproc_dump(entry->filename,
                         g_options.cpu_type, g_options.float_type,
                         g_options.const_symbols,
                         g_options.includes);
        }
        return EXIT_SUCCESS;
    }

    // parse the source files
    if (g_options.dump_level == 5) {
        FileEntry* entry = NULL;
        DL_FOREACH(g_options.files, entry) {
            printf("Parse source file: %s\n", entry->filename);
            Stmt* stmts = NULL;
            if (!parse_source_file(entry->filename,
                                   g_options.cpu_type, g_options.float_type,
                                   g_options.const_symbols,
                                   g_options.includes, &stmts)) {
                stmts_free_all(&stmts);
                return EXIT_FAILURE;
            }
            stmts_dump(&stmts);
            stmts_free_all(&stmts);
        }
        return EXIT_SUCCESS;
    }

    // assemble the source files
    if (g_options.dump_level == 6) {
        FileEntry* entry = NULL;
        DL_FOREACH(g_options.files, entry) {
            Module* mod = NULL;
            if (!assemble_file(entry->filename,
                               file_replace_ext(entry->filename, ".o"),
                               g_options.cpu_type, g_options.float_type,
                               g_options.const_symbols,
                               g_options.includes, &mod)) {
                module_free(mod);
                return EXIT_FAILURE;
            }
            module_dump(mod);
            module_free(mod);
        }
        return EXIT_SUCCESS;
    }

    error("Not implemented");

    return g_errors.count ? EXIT_FAILURE : EXIT_SUCCESS;
}
