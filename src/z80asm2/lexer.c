//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "errors.h"
#include "lexer.h"
#include "options.h"
#include "source.h"
#include "uthash.h"
#include "utils.h"
#include "utlist.h"
#include "utstring.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//-----------------------------------------------------------------------------
// Token Type
//-----------------------------------------------------------------------------
const char* token_type_to_string(TokenType type) {
    static const char* token_strings[] = {
#define X(name, str) str,
#include "tokens.def"
#undef X
    };

    if (type >= 0 && type < sizeof(token_strings) / sizeof(token_strings[0])) {
        return token_strings[type];
    }
    else {
        return "UnknownToken";
    }
}

//-----------------------------------------------------------------------------
// Keyword
//-----------------------------------------------------------------------------
const char* keyword_to_string(Keyword type) {
    static const char* keyword_strings[] = {
#define X(name, str) str,
#include "keywords.def"
#undef X
    };

    if (type >= 0 && type < sizeof(keyword_strings) / sizeof(keyword_strings[0])) {
        return keyword_strings[type];
    }
    else {
        return "UnknownKeyword";
    }
}

typedef struct KeywordEntry {
    const char* text;
    Keyword keyword;
    UT_hash_handle hh;
} KeywordEntry;

Keyword keyword_lookup(const char* text, size_t size) {
    static KeywordEntry* kw_table = NULL;
    if (kw_table == NULL) {
        // Initialize the keyword hash table
#define X(name, str) \
            do { \
                KeywordEntry* entry = xnew(KeywordEntry); \
                entry->text = str; \
                entry->keyword = name; \
                HASH_ADD_STR(kw_table, text, entry); \
            } while (0);
#include "keywords.def"
#undef X
    }

    // convert input text to upper case for case-insensitive comparison
    char* buffer = xmalloc(size + 1);
    for (size_t i = 0; i < size; i++) {
        buffer[i] = (char)ascii_toupper(text[i]);
    }
    buffer[size] = '\0';

    // lookup the upper case text in the keyword hash table
    KeywordEntry* entry = NULL;
    HASH_FIND_STR(kw_table, buffer, entry);
    if (entry != NULL) {
        xfree(buffer);
        return entry->keyword;
    }

    xfree(buffer);
    return KW_NONE;
}

Token* token_clone(const Token* token) {
    if (token == NULL) {
        return NULL;
    }
    Token* new_token = xnew(Token);
    *new_token = *token;
    new_token->next = NULL;
    new_token->prev = NULL;
    return new_token;
}

Token* tokens_clone_all(const Token* head) {
    Token* new_head = NULL;
    const Token* token;
    DL_FOREACH(head, token) {
        Token* new_token = token_clone(token);
        DL_APPEND(new_head, new_token);
    }
    return new_head;
}

//-----------------------------------------------------------------------------
// tokens
//-----------------------------------------------------------------------------
void tokens_free_all(Token** head) {
    Token* token, * tmp;
    DL_FOREACH_SAFE(*head, token, tmp) {
        DL_DELETE(*head, token);
        xfree(token);
    }
}

void tokens_remove_last_eol(Token** head) {
    Token* token, * tmp;
    DL_FOREACH_SAFE(*head, token, tmp) {
        if (token->type == TK_EOL && token->next == NULL) {
            DL_DELETE(*head, token);
            xfree(token);
        }
    }
}

//-----------------------------------------------------------------------------
// tokens dump
//-----------------------------------------------------------------------------
void token_dump(const Token* token) {
    printf("%s:%d:%d: %s",
           token->filename, token->line_num, token->column,
           token_type_to_string(token->type));

    if (token->type == TK_IDENT) {
        printf("(kw=%s,str=\"%s\")", keyword_to_string(token->keyword),
               token->value.str_value ? token->value.str_value : "");
    }
    else if (token->type == TK_INT) {
        printf("=%d", token->value.int_value);
    }
    else if (token->type == TK_FLOAT) {
        printf("=%g", token->value.float_value);
    }
    else if (token->type == TK_STR) {
        printf("=%s", format_c_string(token->value.str_value ?
                                      token->value.str_value : ""));
    }

    if (token->text && token->length > 0) {
        printf(" text=%s (col=%d, len=%d)", token->text, token->column,
               token->length);
    }

    printf("\n");
}

void tokens_dump(const Token* head) {
    const Token* token;
    DL_FOREACH(head, token) {
        token_dump(token);
    }
}

const char* tokens_to_string(const Token* head) {
    UT_string* str;
    utstring_new(str);

    if (head == NULL) {
        utstring_printf(str, "(null)");
    }
    else {
        int last_col = 0;
        for (const Token* p = head; p != NULL; p = p->next) {
            // add space if needed
            if (p->column > last_col) {
                // add space if source had a space
                utstring_printf(str, " ");
            }
            last_col = p->column + p->length;

            // output token value
            char last_char = utstring_len(str) > 0 ?
                             utstring_body(str)[utstring_len(str) - 1] : '\0';
            switch (p->type) {
            case TK_EOL:
                utstring_printf(str, "\n");
                break;
            case TK_IDENT:
                if (ascii_isalnum(last_char) || last_char == '_') {
                    utstring_printf(str, " ");
                }
                utstring_printf(str, "%s", p->value.str_value);
                break;
            case TK_INT:
                if (ascii_isalnum(last_char) || last_char == '_') {
                    utstring_printf(str, " ");
                }
                utstring_printf(str, "%s",
                                format_number(p->value.int_value));
                break;
            case TK_FLOAT:
                if (ascii_isalnum(last_char) || last_char == '_') {
                    utstring_printf(str, " ");
                }
                utstring_printf(str, "%g", p->value.float_value);
                break;
            case TK_STR:
                utstring_printf(str, "%s",
                                format_c_string(p->value.str_value));
                break;
            case TK_STRINGIZE:
                utstring_printf(str, "%s",
                                format_c_string(p->value.str_value));
                break;
            case TK_MODULO:
                utstring_printf(str, "%% ");    // bacause %1010 is a valid number
                break;
            case TK_ASMPC:
                utstring_printf(str, "$");
                break;

            case TK_PLUS:
            case TK_MINUS:
            case TK_MULTIPLY:
            case TK_DIVIDE:
            case TK_POWER:
            case TK_BITWISE_AND:
            case TK_BITWISE_OR:
            case TK_BITWISE_XOR:
            case TK_BITWISE_NOT:
            case TK_LEFT_SHIFT:
            case TK_RIGHT_SHIFT:
            case TK_LOGICAL_AND:
            case TK_LOGICAL_OR:
            case TK_LOGICAL_XOR:
            case TK_LOGICAL_NOT:
            case TK_EQUAL:
            case TK_NOT_EQUAL:
            case TK_LESS_THAN:
            case TK_LESS_THAN_EQUAL:
            case TK_GREATER_THAN:
            case TK_GREATER_THAN_EQUAL:
            case TK_LEFT_PAREN:
            case TK_RIGHT_PAREN:
            case TK_LEFT_BRACKET:
            case TK_RIGHT_BRACKET:
            case TK_LEFT_BRACE:
            case TK_RIGHT_BRACE:
            case TK_COMMA:
            case TK_COLON:
            case TK_DOT:
            case TK_QUESTION:
            case TK_HASH:
            case TK_DOUBLE_HASH:
            case TK_DOLLAR:
            case TK_BACKSLASH:
            default:
                if (ascii_isalnum(last_char) || last_char == '_') {
                    if (p->text && p->text[0] != '\0' &&
                            (ascii_isalnum(p->text[0]) || p->text[0] == '_')
                       ) {
                        utstring_printf(str, " ");
                    }
                }
                utstring_printf(str, "%s", p->text);
                break;
            }
        }
    }

    const char* result = spool_add(utstring_body(str));
    utstring_free(str);
    return result;
}

//-----------------------------------------------------------------------------
// IX<->IY swapping
//-----------------------------------------------------------------------------
static bool is_ixy_keyword(Keyword keyword) {
    return keyword == KW_IX || keyword == KW_IXH || keyword == KW_IXL ||
           keyword == KW_IY || keyword == KW_IYH || keyword == KW_IYL ||
           keyword == KW_AIX || keyword == KW_AIY ||
           keyword == KW_PIX || keyword == KW_PIY ||
           keyword == KW_XIX || keyword == KW_XIY ||
           keyword == KW_YIX || keyword == KW_YIY ||
           keyword == KW_ZIX || keyword == KW_ZIY;
}

static void swap_ixy(const char** ident, Keyword* keyword) {
    size_t size = strlen(*ident);
    char* buffer = xmalloc(size);
    for (size_t i = 0; i < size; i++) {
        switch ((*ident)[i]) {
        case 'x':
            buffer[i] = 'y';
            break;
        case 'X':
            buffer[i] = 'X';
            break;
        case 'y':
            buffer[i] = 'x';
            break;
        case 'Y':
            buffer[i] = 'X';
            break;
        default:
            buffer[i] = (*ident)[i];
        }
    }

    *ident = spool_add_n(buffer, size);
    *keyword = keyword_lookup(buffer, size);
    xfree(buffer);
}

//-----------------------------------------------------------------------------
// String scanning
//-----------------------------------------------------------------------------
static bool parse_c_escape(const SourceLine* line, const char** pp,
                           const char* unterminated_msg, char* out
                          ) {
    const char* s = *pp;
    char esc = *s++;
    int value;

    if (esc == '\0') {
        error_at_line(line, "%s", unterminated_msg);
        return false;
    }

    switch (esc) {
    case '\\':
        value = '\\';
        break;
    case '\'':
        value = '\'';
        break;
    case '"':
        value = '"';
        break;
    case '?':
        value = '?';
        break;
    case 'a':
        value = '\a';
        break;
    case 'b':
        value = '\b';
        break;
    case 'f':
        value = '\f';
        break;
    case 'n':
        value = '\n';
        break;
    case 'r':
        value = '\r';
        break;
    case 't':
        value = '\t';
        break;
    case 'v':
        value = '\v';
        break;
    case 'e':
        value = '\x1b';
        break;

    case 'x': {
        unsigned int hex = 0;
        if (!ascii_isxdigit(*s)) {
            error_at_line(line, "Invalid hex escape sequence");
            return false;
        }
        while (ascii_isxdigit(*s)) {
            hex = hex * 16 + ascii_digit_value(*s++);
        }
        value = (int)(hex & 0xFF);
        break;
    }

    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7': {
        unsigned int oct = (unsigned int)(esc - '0');
        for (int i = 0; i < 2; i++) {
            if (*s >= '0' && *s <= '7') {
                oct = oct * 8 + (unsigned int)(*s - '0');
                s++;
            }
            else {
                break;
            }
        }
        value = (int)(oct & 0xFF);
        break;
    }

    default:
        error_at_line(line, "Unknown escape sequence");
        return false;
    }

    *pp = s;
    *out = (char)value;
    return true;
}

static bool scan_raw_string(const SourceLine* line,
                            const char** pp, const char** pvalue
                           ) {
    const char* p0 = *pp;
    const char* p = p0;
    char end_quote = (*p == '<') ? '>' : '"';
    p++;    // skip opening quote
    while (*p && *p != end_quote) {
        p++;
    }
    if (*p == end_quote) {
        p++;    // skip closing quote
        *pvalue = spool_add_n(p0 + 1, (p - 1) - (p0 + 1));
        *pp = p;
        return true;
    }

    error_at_line(line, "Unterminated string literal");
    return false;
}

static bool scan_cooked_string(const SourceLine* line,
                               const char** pp, const char** pvalue
                              ) {
    const char* p = *pp;
    const char* p0 = p;
    UT_string* cooked = NULL;
    utstring_new(cooked);

    p++;    // skip opening quote
    while (*p) {
        char c = *p++;

        if (c == '"') {
            *pvalue = spool_add(utstring_body(cooked));
            *pp = p;
            utstring_free(cooked);
            return true;
        }

        if (c == '\\') {
            char out;
            if (!parse_c_escape(line, &p, "Unterminated string literal", &out)) {
                *pp = p0;
                utstring_free(cooked);
                return false;
            }
            utstring_bincpy(cooked, &out, 1);
        }
        else {
            utstring_bincpy(cooked, &c, 1);
        }
    }

    error_at_line(line, "Unterminated string literal");
    *pp = p0;
    utstring_free(cooked);
    return false;
}

static bool scan_string(const SourceLine* line,
                        const char** pp, bool raw_strings, const char** pvalue
                       ) {
    if (raw_strings) {
        return scan_raw_string(line, pp, pvalue);
    }
    else {
        return scan_cooked_string(line, pp, pvalue);
    }
}

static bool scan_char_literal(const SourceLine* line,
                              const char** pp, int* pvalue
                             ) {
    const char* p0 = *pp;
    const char* p = p0;
    *pvalue = 0;

    p++; // skip opening quote
    if (*p == '\0') {
        error_at_line(line, "Unterminated character literal");
        *pp = p0;
        return false;
    }

    if (*p == '\'') {
        error_at_line(line, "Empty character literal");
        *pp = p0;
        return false;
    }

    if (*p == '\\') {
        char out;
        p++;
        if (!parse_c_escape(line, &p, "Unterminated character literal", &out)) {
            *pp = p0;
            return false;
        }
        *pvalue = (unsigned char)out;
    }
    else {
        *pvalue = (unsigned char) * p;
        p++;
    }

    if (*p != '\'') {
        if (*p == '\0') {
            error_at_line(line, "Unterminated character literal");
        }
        else {
            error_at_line(line, "Invalid character literal");
        }
        *pp = p0;
        return false;
    }

    p++;  // consume closing quote
    *pp = p;
    return true;
}

//-----------------------------------------------------------------------------
// Number scanning
//-----------------------------------------------------------------------------
static bool scan_digits(const SourceLine* line,
                        const char** pp, int base, int* pvalue
                       ) {
    const char* p0 = *pp;
    const char* p = p0;
    int value = 0;
    while (*p && (*p == '_' || ascii_isxdigit(*p))) {
        if (*p == '_') {
            p++;    // digit grouping
        }
        else {
            int digit = ascii_digit_value(*p);
            if (digit < 0 || digit >= base) {
                error_at_line(line, "Invalid digit '%c' in base %d", *p, base);
                *pp = p0;
                return false;
            }
            value = value * base + digit;
            p++;
        }
    }

    if (ascii_isalnum(*p)) {
        error_at_line(line, "Invalid number literal");
        *pp = p0;
        return false;
    }

    *pp = p;
    *pvalue = value;
    return true;
}

static bool scan_bitmap(const SourceLine* line,
                        const char** pp, int* pvalue
                       ) {
    const char* p0 = *pp;
    const char* p = p0;
    int value = 0;
    p++;    // skip opening quote
    while (*p && *p != '"') {
        if (*p == '#') {
            value = 2 * value + 1;
            p++;
        }
        else if (*p == '-') {
            value = 2 * value;
            p++;
        }
        else {
            error_at_line(line, "Invalid character '%c' in bitmask", *p);
            *pp = p0;
            return false;
        }
    }
    if (*p != '"') {
        error_at_line(line, "Unterminated bitmask string");
        *pp = p0;
        return false;
    }
    p++;    // skip closing quote

    *pp = p;
    *pvalue = value;
    return true;
}

static bool is_suffix_form(const char** pp, int base, char suffix,
                           int* pvalue) {
    const char* p0 = *pp;
    const char* p = p0;

    int value = 0;
    while (*p && (*p == '_' || ascii_isxdigit(*p))) {
        if (ascii_toupper(*p) == ascii_toupper(suffix)) {
            break;
        }
        else if (*p == '_') {
            p++;    // digit grouping
        }
        else {
            int digit = ascii_digit_value(*p);
            if (digit < 0 || digit >= base) {
                *pp = p0;
                return false;
            }
            value = value * base + digit;
            p++;
        }
    }

    if (ascii_toupper(*p) != ascii_toupper(suffix)) {
        *pp = p0;
        return false;
    }
    p++;    // skip suffix

    if (ascii_isalnum(*p)) {
        *pp = p0;
        return false;
    }

    *pp = p;
    *pvalue = value;
    return true;
}

static bool is_double_form(const char** pp, double* pvalue) {
    const char* p0 = *pp;
    const char* p = p0;
    UT_string* digits = NULL;
    utstring_new(digits);
    bool got_digits = false;

    // integer part
    while (*p && (*p == '_' || ascii_isdigit(*p))) {
        if (*p != '_') {
            utstring_bincpy(digits, p, 1);
            got_digits = true;
        }
        p++;
    }

    // must have '.' or 'e'
    if (*p != '.' && *p != 'e' && *p != 'E') {
        utstring_free(digits);
        *pp = p0;
        return false;
    }

    // fractional part
    if (*p == '.') {
        utstring_bincpy(digits, p, 1);
        p++;    // skip '.'
        while (*p && (*p == '_' || ascii_isdigit(*p))) {
            if (*p != '_') {
                utstring_bincpy(digits, p, 1);
                got_digits = true;
            }
            p++;
        }
    }

    // must have at least one digit in integer or fractional part
    if (!got_digits) {
        utstring_free(digits);
        *pp = p0;
        return false;
    }

    // exponent
    if (*p == 'e' || *p == 'E') {
        utstring_bincpy(digits, p, 1);
        p++;    // skip 'e'

        if (*p == '-' || *p == '+') {
            utstring_bincpy(digits, p, 1);
            p++;    // skip sign
        }

        if (!ascii_isdigit(*p)) {
            utstring_free(digits);
            *pp = p0;
            return false;
        }

        while (*p && (*p == '_' || ascii_isdigit(*p))) {
            if (*p != '_') {
                utstring_bincpy(digits, p, 1);
            }
            p++;
        }
    }

    *pvalue = strtod(utstring_body(digits), NULL);
    utstring_free(digits);
    *pp = p;
    return true;
}

//-----------------------------------------------------------------------------
// Local labels scanning
//-----------------------------------------------------------------------------
bool is_local_label(const char** pp) {
    // scan for ident? '@' ident
    const char* p0 = *pp;
    const char* p = p0;

    // must start with letter, '_' or '@'
    if (!(ascii_isalpha(*p) || *p == '_' || *p == '@')) {
        return false;
    }

    // optional identifier
    while (ascii_isalnum(*p) || *p == '_') {
        p++;
    }

    // '@'
    if (*p != '@') {
        return false;
    }
    p++;

    // identifier
    if (!(ascii_isalpha(*p) || *p == '_')) {
        return false;
    }
    while (ascii_isalnum(*p) || *p == '_') {
        p++;
    }

    *pp = p;
    return true;
}

//-----------------------------------------------------------------------------
// upper case identifier
//-----------------------------------------------------------------------------
static const char* ident_to_upper(const char* ident) {
    size_t size = strlen(ident);
    char* upper = xmalloc(size);
    for (size_t i = 0; i < size; i++) {
        upper[i] = (char)ascii_toupper(ident[i]);
    }
    const char* ident_upper = spool_add_n(upper, size);
    xfree(upper);
    return ident_upper;
}

//-----------------------------------------------------------------------------
// Scanning
//-----------------------------------------------------------------------------
static Token* emit_token(
    Token** tokens,
    TokenType type,
    const SourceLine* line,
    const char* p0,
    const char* start,
    const char* end) {
    Token* t = xnew(Token);

    t->type = type;
    t->keyword = KW_NONE;
    t->text = spool_add_n(start, end - start);
    t->filename = line->filename;
    t->line_num = line->line_num;
    t->column = (int)(start - p0);
    t->length = (int)(end - start);

    DL_APPEND(*tokens, t);
    return t;
}

bool scan_source(Token** tokens, const SourceLine* lines) {
    bool ok = true;
    const SourceLine* line = NULL;
    DL_FOREACH(lines, line) {
        bool saw_include = false;
        const char* p0 = line->text;
        const char* p = p0;
        while (*p) {
            const char* start = p;

            // white space
            if (ascii_isspace(*p)) {
                while (ascii_isspace(*p)) {
                    p++;
                }
                continue;
            }

            // line comments
            if (*p == ';') {
                p += strlen(p);
                break;
            }

            if (p[0] == '/' && p[1] == '/') {
                p += strlen(p);
                break;
            }

            // block comments
            if (p[0] == '/' && p[1] == '*') {
                p += 2;
                const SourceLine* start_line = line;
                while (true) {
                    const char* end = strstr(p, "*/");
                    if (end) {
                        p = end + 2;
                        break;
                    }
                    else {
                        if (line->next == NULL) {
                            error_at_line(start_line, "Block comment not ended");
                            ok = false;
                            break;
                        }
                        else {
                            line = line->next;
                            p0 = p = line->text;
                        }
                    }
                }

                if (ok) {
                    continue;
                }
                else {
                    break;
                }
            }

            // strings
            if (*p == '"') {
                const char* str_value = NULL;
                if (scan_string(line, &p,
                                saw_include || g_options.raw_strings,
                                &str_value)
                   ) {
                    emit_token(tokens, TK_STR, line, p0, start, p)->value.str_value = str_value;
                    saw_include = false;
                }
                else {
                    ok = false;
                    break;
                }
                continue;
            }

            // literal character
            if (*p == '\'') {
                int char_value = 0;
                if (scan_char_literal(line, &p, &char_value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = char_value;
                }
                else {
                    ok = false;
                    break;
                }
                continue;
            }

            // operators
            if (*p == '+') {
                p++;
                emit_token(tokens, TK_PLUS, line, p0, start, p);
                continue;
            }

            if (*p == '-') {
                p++;
                emit_token(tokens, TK_MINUS, line, p0, start, p);
                continue;
            }

            if (p[0] == '*' && p[1] == '*') {
                p += 2;
                emit_token(tokens, TK_POWER, line, p0, start, p);
                continue;
            }

            if (*p == '*') {
                p++;
                emit_token(tokens, TK_MULTIPLY, line, p0, start, p);
                continue;
            }

            if (*p == '/') {
                p++;
                emit_token(tokens, TK_DIVIDE, line, p0, start, p);
                continue;
            }

            if ((p[0] == '%' || p[0] == '@') &&
                    (p[1] == '0' || p[1] == '1')) { // binary number
                p++;    // skip prefix
                int value = 0;
                if (scan_digits(line, &p, 2, &value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = value;
                }
                else {
                    ok = false;
                    break;
                }
                continue;
            }

            if ((p[0] == '%' || p[0] == '@') &&
                    p[1] == '"') { // bitmap
                p++;    // skip prefix
                int value = 0;
                if (scan_bitmap(line, &p, &value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = value;
                }
                else {
                    ok = false;
                    break;
                }
                continue;
            }

            if (*p == '%') {
                p++;
                emit_token(tokens, TK_MODULO, line, p0, start, p);
                continue;
            }

            if (p[0] == '&' && p[1] == '&') {
                p += 2;
                emit_token(tokens, TK_LOGICAL_AND, line, p0, start, p);
                continue;
            }

            if (*p == '&') {
                p++;
                emit_token(tokens, TK_BITWISE_AND, line, p0, start, p);
                continue;
            }

            if (p[0] == '|' && p[1] == '|') {
                p += 2;
                emit_token(tokens, TK_LOGICAL_OR, line, p0, start, p);
                continue;
            }

            if (*p == '|') {
                p++;
                emit_token(tokens, TK_BITWISE_OR, line, p0, start, p);
                continue;
            }

            if (p[0] == '^' && p[1] == '^') {
                p += 2;
                emit_token(tokens, TK_LOGICAL_XOR, line, p0, start, p);
                continue;
            }

            if (*p == '^') {
                p++;
                emit_token(tokens, TK_BITWISE_XOR, line, p0, start, p);
                continue;
            }

            if (*p == '~') {
                p++;
                emit_token(tokens, TK_BITWISE_NOT, line, p0, start, p);
                continue;
            }

            if ((p[0] == '!' && p[1] == '=') ||
                    (p[0] == '<' && p[1] == '>')) {
                p += 2;
                emit_token(tokens, TK_NOT_EQUAL, line, p0, start, p);
                continue;
            }

            if (*p == '!') {
                p++;
                emit_token(tokens, TK_LOGICAL_NOT, line, p0, start, p);
                continue;
            }

            if (p[0] == '=' && p[1] == '=') {
                p += 2;
                emit_token(tokens, TK_EQUAL, line, p0, start, p);
                continue;
            }

            if (*p == '=') {
                p++;
                emit_token(tokens, TK_EQUAL, line, p0, start, p);
                continue;
            }

            if (*p == '<' && saw_include) {
                const char* str_value = NULL;
                if (scan_string(line, &p, /*raw_string=*/true, &str_value)) {
                    emit_token(tokens, TK_STR, line, p0, start, p)->value.str_value = str_value;
                    saw_include = false;
                }
                else {
                    ok = false;
                    break;
                }
                continue;
            }

            if (p[0] == '<' && p[1] == '<') {
                p += 2;
                emit_token(tokens, TK_LEFT_SHIFT, line, p0, start, p);
                continue;
            }

            if (p[0] == '>' && p[1] == '>') {
                p += 2;
                emit_token(tokens, TK_RIGHT_SHIFT, line, p0, start, p);
                continue;
            }

            if (p[0] == '<' && p[1] == '=') {
                p += 2;
                emit_token(tokens, TK_LESS_THAN_EQUAL, line, p0, start, p);
                continue;
            }

            if (p[0] == '>' && p[1] == '=') {
                p += 2;
                emit_token(tokens, TK_GREATER_THAN_EQUAL, line, p0, start, p);
                continue;
            }

            if (*p == '<') {
                p++;
                emit_token(tokens, TK_LESS_THAN, line, p0, start, p);
                continue;
            }

            if (*p == '>') {
                p++;
                emit_token(tokens, TK_GREATER_THAN, line, p0, start, p);
                continue;
            }

            // delimiters
            if (*p == '(') {
                p++;
                emit_token(tokens, TK_LEFT_PAREN, line, p0, start, p);
                continue;
            }

            if (*p == ')') {
                p++;
                emit_token(tokens, TK_RIGHT_PAREN, line, p0, start, p);
                continue;
            }

            if (*p == '[') {
                p++;
                emit_token(tokens, TK_LEFT_BRACKET, line, p0, start, p);
                continue;
            }

            if (*p == ']') {
                p++;
                emit_token(tokens, TK_RIGHT_BRACKET, line, p0, start, p);
                continue;
            }

            if (*p == '{') {
                p++;
                emit_token(tokens, TK_LEFT_BRACE, line, p0, start, p);
                continue;
            }

            if (*p == '}') {
                p++;
                emit_token(tokens, TK_RIGHT_BRACE, line, p0, start, p);
                continue;
            }

            if (*p == ',') {
                p++;
                emit_token(tokens, TK_COMMA, line, p0, start, p);
                continue;
            }

            if (*p == ':') {
                p++;
                emit_token(tokens, TK_COLON, line, p0, start, p);
                continue;
            }

            if (*p == '?') {
                p++;
                emit_token(tokens, TK_QUESTION, line, p0, start, p);
                continue;
            }

            if (p[0] == '#' && p[1] == '#') {
                p += 2;
                emit_token(tokens, TK_DOUBLE_HASH, line, p0, start, p);
                continue;
            }

            if (*p == '#') {
                p++;
                emit_token(tokens, TK_HASH, line, p0, start, p);
                continue;
            }

            if (p[0] == '$' && ascii_isxdigit(p[1])) { // hex number
                p++;    // skip prefix
                int value = 0;
                if (scan_digits(line, &p, 16, &value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = value;
                }
                else {
                    ok = false;
                    break;
                }
                continue;
            }

            if (*p == '$') {
                p++;
                emit_token(tokens, TK_DOLLAR, line, p0, start, p);
                continue;
            }

            if (*p == '\\') {
                p++;
                emit_token(tokens, TK_BACKSLASH, line, p0, start, p);
                continue;
            }

            // numbers
            {
                int value = 0;
                if (ascii_isdigit(*p) && is_suffix_form(&p, 16, 'H', &value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = value;
                    continue;
                }
            }
            {
                int value = 0;
                if (ascii_isdigit(*p) && is_suffix_form(&p, 10, 'D', &value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = value;
                    continue;
                }
            }
            {
                int value = 0;
                if (ascii_isdigit(*p) && is_suffix_form(&p, 2, 'B', &value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = value;
                    continue;
                }
            }

            if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X') &&
                    ascii_isxdigit(p[2])
               ) { // hex number
                p += 2;    // skip prefix
                int value = 0;
                if (scan_digits(line, &p, 16, &value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = value;
                }
                else {
                    ok = false;
                    break;
                }
                continue;
            }

            if (p[0] == '0' && (p[1] == 'b' || p[1] == 'B') &&
                    (p[2] == '0' || p[2] == '1')
               ) { // binary number
                p += 2;    // skip prefix
                int value = 0;
                if (scan_digits(line, &p, 2, &value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = value;
                }
                else {
                    ok = false;
                    break;
                }
                continue;
            }
            {
                double value = 0.0;
                if ((*p == '.' || ascii_isdigit(*p)) &&
                        is_double_form(&p, &value)
                   ) {
                    emit_token(tokens, TK_FLOAT, line, p0, start, p)->value.float_value = value;
                    continue;
                }
            }
            if (ascii_isdigit(*p)) { // number
                int value = 0;
                if (scan_digits(line, &p, 10, &value)) {
                    emit_token(tokens, TK_INT, line, p0, start, p)->value.int_value = value;

                    // set saw_include after "# number" - cpp line directive
                    if ((*tokens)->prev && (*tokens)->prev->type == TK_INT &&
                            (*tokens)->prev->prev && (*tokens)->prev->prev->type == TK_HASH) {
                        saw_include = true;
                    }
                }
                else {
                    ok = false;
                    break;
                }
                continue;
            }

            // period must be checked after numbers, because it can be part of a floating-point number
            if (*p == '.') {
                p++;
                emit_token(tokens, TK_DOT, line, p0, start, p);
                continue;
            }

            // identifiers
            if (is_local_label(&p)) {
                // check for upper-case option
                const char* ident = spool_add_n(start, p - start);
                if (g_options.ucase_ident) {
                    ident = ident_to_upper(ident);
                }

                emit_token(tokens, TK_IDENT, line, p0, start, p)->value.str_value = ident;
                continue;
            }

            if (ascii_isalpha(*p) || *p == '_') {
                // collect letters, numbers, '_'
                while (ascii_isalnum(*p) || *p == '_') {
                    p++;
                }

                // check for alternative registers
                if (*p == '\'' &&
                        keyword_lookup(start, p + 1 - start) != KW_NONE
                   ) {
                    p++;
                }

                // get keyword
                Keyword keyword = keyword_lookup(start, p - start);

                // check for upper-case option
                const char* ident = spool_add_n(start, p - start);
                if (g_options.ucase_ident) {
                    ident = ident_to_upper(ident);
                }

                // check for ASMPC
                if (keyword == KW_ASMPC) {
                    emit_token(tokens, TK_ASMPC, line, p0, start, p);
                    continue;
                }

                // check for IX<->IY swap
                if (g_options.swap_ixiy && is_ixy_keyword(keyword)) {
                    swap_ixy(&ident, &keyword);
                }

                // check for INCLUDE, INCBIN, BINARY, LINE, C_LINE
                // all need raw_strings on the next string token
                if (keyword == KW_INCLUDE ||
                        keyword == KW_INCBIN ||
                        keyword == KW_BINARY ||
                        keyword == KW_LINE ||
                        keyword == KW_C_LINE
                   ) {
                    saw_include = true;
                }

                Token* t = emit_token(tokens, TK_IDENT, line, p0, start, p);
                t->keyword = keyword;
                t->value.str_value = ident;
                continue;
            }

            // token not recognized
            error_at_line(line, "Invalid character '%c'", *p);
            ok = false;
            break;
        }

        // add end of line
        emit_token(tokens, TK_EOL, line, p0, p, p);
    }

    return ok;
}

bool scan_text(Token** tokens, const char* text,
               const char* error_filename, int error_line_num
              ) {
    // create a SourceLine for the text input
    SourceLine* line = xnew(SourceLine);
    line->text = xstrdup(text);
    line->filename = spool_add(error_filename);
    line->line_num = error_line_num;

    // create a list of SourceLine with a single line
    SourceLine* lines = NULL;
    DL_APPEND(lines, line);

    bool result = scan_source(tokens, lines);

    // cleanup
    source_lines_free_all(&lines);

    return result;
}
