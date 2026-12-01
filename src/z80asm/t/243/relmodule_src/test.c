#include "relmodule.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s file.rel\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    const char* rel_file = argv[1];
    RelModule* rel = rel_module_new();
    bool ok = rel_module_parse(rel, rel_file);
    rel_module_free(rel);

    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
