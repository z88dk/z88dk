//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "const_symbols.h"
#include "errors.h"
#include "options.h"
#include "uthash.h"
#include "utils.h"

void const_symbols_free_all(ConstSymbol** head) {
    ConstSymbol* elem, * tmp;
    HASH_ITER(hh, *head, elem, tmp) {
        HASH_DEL(*head, elem);  // delete; head advances to next
        xfree(elem);
    }
}

static void const_symbols_add_internal(ConstSymbol** head, const char* name,
                                       int value,
                                       const char* filename, int line_num,
                                       bool replace
                                      ) {
    ConstSymbol* elem;
    HASH_FIND_STR(*head, name, elem);  // elem: output pointer

    if (elem != NULL) {
        if (replace) {
            elem->filename = spool_add(filename);
            elem->line_num = line_num;
            elem->value = value;

            if (g_options.verbose) {
                printf("Replace constant: %-8s = %8s at %s:%d\n",
                       name, format_number(value), filename, line_num);
            }
        }
        else {
            error_at_filename(filename, line_num,
                              "Constant symbol '%s' already defined at %s:%d",
                              name, elem->filename, elem->line_num);
        }
        return;
    }

    elem = xnew(ConstSymbol);
    elem->name = spool_add(name);
    elem->filename = spool_add(filename);
    elem->line_num = line_num;
    elem->value = value;
    HASH_ADD_STR(*head, name, elem);

    if (g_options.verbose) {
        printf("Define constant:  %-8s = %8s at %s:%d\n",
               name, format_number(value), filename, line_num);
    }
}

void const_symbols_add(ConstSymbol** head, const char* name, int value,
                       const char* filename, int line_num
                      ) {
    const_symbols_add_internal(head, name, value, filename, line_num, false);
}

void const_symbols_replace(ConstSymbol** head, const char* name, int value,
                           const char* filename, int line_num
                          ) {
    const_symbols_add_internal(head, name, value, filename, line_num, true);
}

const ConstSymbol* const_symbols_lookup(const ConstSymbol* const* head,
                                        const char* name) {
    ConstSymbol* elem;
    HASH_FIND_STR(*head, name, elem);  // elem: output pointer
    return elem;
}

