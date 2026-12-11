//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include <stdbool.h>
#include <stdio.h>

typedef struct SourceLine SourceLine;

// tokens
typedef enum {
#define X(name, str) name,
#include "tokens.def"
#undef X
} TokenType;

const char* token_type_to_string(TokenType type);

// keywords
typedef enum {
#define X(name, str) name,
#include "keywords.def"
#undef X
} Keyword;

const char* keyword_type_to_string(Keyword type);
Keyword keyword_lookup(const char* text, size_t size);

// tokens
typedef struct Token {
    TokenType type;         // token type
    Keyword keyword;        // valid if type == TK_IDENT
    const char* text;       // token text in source line, in string pool
    const char* filename;   // source file this token belongs to, in string pool
    int line_num;           // line number of token in source file
    int column;             // column of token in source line
    int length;             // length of token in source line
    struct Token* next, * prev; // linked list
    union {                 // lexical value of token
        int int_value;      // for TK_INT
        double float_value; // for TK_FLOAT
        const char* str_value; // for TK_STRING, TK_IDENT, in string pool
    } value;
} Token;

Token* token_clone(const Token* token);
Token* tokens_clone_all(const Token* head);
void tokens_free_all(Token** head);
void tokens_remove_last_eol(Token** head);

void token_dump(const Token* token, FILE* fp);
void tokens_dump(const Token* head, FILE* fp);
const char* tokens_to_string(const Token* head);

bool scan_source(Token** tokens, const SourceLine* lines);
bool scan_text(Token** tokens, const char* text,
               const char* error_filename, int error_line_num);
