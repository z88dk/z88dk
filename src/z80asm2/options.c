//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "../config.h"
#include "options.h"
#include "utils.h"
#include "utlist.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Options g_options;

//-----------------------------------------------------------------------------
// version
//-----------------------------------------------------------------------------
#define COPYRIGHT		"Paulo Custodio 2011-2026"
#define COPYRIGHT_MSG	"Z80 Macro Assembler " Z88DK_VERSION "\n(c) " COPYRIGHT

static void exit_copyright(void) {
    printf("%s\n", COPYRIGHT_MSG);
    exit(EXIT_SUCCESS);
}

//-----------------------------------------------------------------------------
// help
//-----------------------------------------------------------------------------
static void exit_help(void) {
    printf("%s\n", COPYRIGHT_MSG);
    printf("\n");
    printf("Usage: z88dk-z80asm [options] files...\n");
    printf("\n");
    printf("Help Options:\n");
    printf("  -h                    Show help options\n");
    printf("  -v                    Be verbose\n");
    printf("\n");
    printf("Preprocessor Options:\n");
    printf("  -IXIY                 Swap IX and IY registers\n");
    printf("  -ucase                Convert identifiers to upper case\n");
    printf("  -raw-strings          Double-quoted strings may include any character\n");
    printf("                        except double quotes\n");
    exit(EXIT_SUCCESS);
}

static void exit_invalid_option(const char* progname, const char* arg) {
    fprintf(stderr, "%s: Invalid option '%s'\n", progname, arg);
    fprintf(stderr, "Type '%s -h' for more information\n", progname);
    exit(EXIT_FAILURE);
}

//-----------------------------------------------------------------------------
// parsing
//-----------------------------------------------------------------------------
bool parse_args(int argc, char* argv[]) {
    const char* progname = file_basename(argv[0]);
    save_progname(progname);

    if (argc < 2) {
        exit_copyright();
    }

    // search for -d and -v upfront
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0) {
            g_options.verbose = true;
        }
        else if (strncmp(argv[i], "-d", 2) == 0) {
            // show command line
            printf("%% %s", progname);
            for (int i = 1; i < argc; i++) {
                printf(" %s", argv[i]);
            }
            printf("\n");
        }
    }

    bool seen_dash_dash = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--") == 0) {
            seen_dash_dash = true;
            continue;
        }

        if (!seen_dash_dash && argv[i][0] == '-') {
            switch (argv[i][1]) {
            case 'd':
                g_options.dump_level = atoi(&argv[i][2]);
                break;
            case 'h':
                if (strcmp(argv[i], "-h") == 0) {
                    exit_help();
                }
                else {
                    exit_invalid_option(progname, argv[i]);
                }
                break;
            case 'I':
                if (strcmp(argv[i], "-IXIY") == 0) {
                    g_options.swap_ixiy = true;
                }
                else {
                    exit_invalid_option(progname, argv[i]);
                }
                break;
            case 'r':
                if (strcmp(argv[i], "-raw-strings") == 0) {
                    g_options.raw_strings = true;
                }
                else {
                    exit_invalid_option(progname, argv[i]);
                }
                break;
            case 'u':
                if (strcmp(argv[i], "-ucase") == 0) {
                    g_options.ucase_ident = true;
                }
                else {
                    exit_invalid_option(progname, argv[i]);
                }
                break;
            case 'v':
                if (strcmp(argv[i], "-v") == 0) {
                    g_options.verbose = true;
                }
                else {
                    exit_invalid_option(progname, argv[i]);
                }
                break;
            default:
                exit_invalid_option(progname, argv[i]);
            }
        }
        else {
            FileEntry* entry = xnew(FileEntry);
            entry->filename = spool_add(argv[i]);
            DL_APPEND(g_options.files, entry);
        }
    }

    return true;
}

void dump_args(FILE* fp) {
    printf("Command line arguments:\n");
    printf("  Verbose: %s\n", g_options.verbose ? "true" : "false");
    printf("  Upper case identifiers: %s\n",
           g_options.ucase_ident ? "true" : "false");
    printf("  Raw strings: %s\n", g_options.raw_strings ? "true" : "false");
    printf("  Swap IX and IY: %s\n", g_options.swap_ixiy ? "true" : "false");
    printf("  Dump level: %d\n", g_options.dump_level);
    FileEntry* entry = NULL;
    DL_FOREACH(g_options.files, entry) {
        fprintf(fp, "File: %s\n", entry->filename);
    }
}
