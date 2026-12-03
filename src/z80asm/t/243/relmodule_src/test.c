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
    if (!rel_module_load(rel, rel_file)) {
        rel_module_free(rel);
        return EXIT_FAILURE;
    }

    rel_module_scan(rel);
    rel_module_parse(rel);
    rel_module_free(rel);

    return EXIT_SUCCESS;
}
