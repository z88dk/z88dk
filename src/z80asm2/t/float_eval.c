#include "errors.h"
#include "float.h"
#include "lexer.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char** argv) {
    Token* tokens = NULL;
    if (argc > 1 && !scan_text(&tokens, argv[1], "float_eval", 1)) {
        tokens_free_all(&tokens);
        return EXIT_FAILURE;
    }
    Token* cursor = tokens;
    double result;
    errno = EDOM;
    bool ok = parse_eval_float(&cursor, &result);
    if (ok) {
        printf("Value=%.17g\n", result);
    }
    printf("Remaining=%s\n", cursor ? token_type_to_string(cursor->type) : "NULL");
    printf("Errors=%d\n", g_errors.count);
    tokens_free_all(&tokens);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
