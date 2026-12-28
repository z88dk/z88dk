/*
 *      Small C+ Compiler
 *      Split into parts djm 3/3/99
 *
 *      This part deals with statements
 *
 *      $Id: stmt.c,v 1.22 2016-04-05 20:23:34 dom Exp $
 */

#include "ccdefs.h"
#include <ctype.h>

static void txt_note(struct nodepair *pair, int before);

static void ns(void);
static Node *compound(void);
static Node *doiferror(void);
static Node *doif(void);
static struct nodepair *doexpr(void);
static Node *dowhile(void);
static Node *dodo(void);
static Node *dofor(void);
static Node *doswitch(void);
static Node *docase(void);
static Node *dodefault(void);
static Node *doreturn(char);
static Node *dobreak(void);
static Node *docont(void);
Node *dostaticassert(void);

/*
 *      Some variables for goto and cleaning up after compound 
 *      statements
 */

extern Node *dogoto(void);
extern Node *dolabel(void);
static Node *docritical(void);
static int lastline = 0;



static int swactive = 0; /* true inside a switch */
static int swdefault = 0; /* default label number, else 0 */




/*
 *      Statement parser
 *
 * called whenever syntax requires a statement.
 * this routine performs that statement
 * and returns a number telling which one
 */
static struct nodepair *statement_inner(void);

/* Compound literals used by a statement are declared just before it */
/* [[nodiscard]]: a call used as a statement throws its result away. A cast
   to void is a different node, so `(void)f();` is the way to say it is meant. */
static void check_nodiscard(Node *node)
{
    Type *ft = NULL;
    const char *name = "function";

    if (!node)
        return;
    if (node->ast_type == AST_COMPOUND_STMT) {
        /* doexpr wraps the (comma separated) expressions; each result is dropped */
        for (size_t i = 0; node->stmts && i < array_len(node->stmts); i++)
            check_nodiscard(array_get_byindex(node->stmts, i));
        return;
    }
    if (node->ast_type == AST_FUNC_CALL && node->sym) {
        ft = node->sym->ctype;
        name = node->sym->name;
    } else if (node->ast_type == AST_FUNCPTR_CALL) {
        ft = node->fntype;
    }
    if (!ft || !(ft->flags & NODISCARD))
        return;
    if (ft->nodiscard_msg)
        warningfmt("unused-result", "Ignoring the result of '%s', declared nodiscard: %s", name, ft->nodiscard_msg);
    else
        warningfmt("unused-result", "Ignoring the result of '%s', declared nodiscard", name);
}

/* A label at the end of a block, or immediately before else, is an
   empty statement. Leave the } or the else for the caller. */
static int label_ends_here(void)
{
    TokenKind k = tk_peek_kind_at_lptr();

    if (k == TK_RBRACE || k == TK_EOF)
        return 1;
    return tk_peek_kw_at_lptr() == KW_ELSE;
}

/* `name :` is a label, whatever else the name is: labels have a name space of their own. */
static int label_ahead(void)
{
    Token *colon;

    if (tk_peek_kind_at_lptr() != TK_IDENT)
        return 0;
    colon = tk_peek(current_tokeniser, 1);
    return colon && colon->kind == TK_COLON;
}

struct nodepair *statement(void)
{
    array *outer = hoist_take();
    struct nodepair *pair = statement_inner();
    array *mine = hoist_take();

    if (mine && array_len(mine)) {
        if (pair->node)
            array_add(mine, pair->node);
        pair->node = ast_compound(mine);
    }
    hoist_set(outer);
    return pair;
}

static struct nodepair *statement_inner(void)
{
    int st = 0;
    int locstatic; /* have we had the static keyword */
    struct nodepair *pair = calloc(1,sizeof(*pair));
    Node   *node;
    char    named[LOOPNAMES];

    /* A label parsed just before names this statement if it is a loop or a switch (C2y named loops) */
    snprintf(named, sizeof(named), "%s", pending_loop_name);
    pending_loop_name[0] = 0;
    loop_name_next[0] = 0;
    blanks();
    if (lineno != lastline) {
        lastline = lineno;
        /* C_LINE markers are emitted by the IR from the per-node
           line fields so they interleave with the body asm. */
    }
    if (tk_peek_kind_at_lptr() == TK_EOF) {
        lastst = st;
        pair->i = st;
        return pair;
    } else {

        attr_parse_pending();
        if (swallow(KW_EXTERN)) {
            dodeclare(EXTERNAL);
            lastst = st;
            pair->i = st;
            return pair;
        }        if (swallow(KW_TYPEDEF)) {
            dodeclare(TYPDEF);
            lastst = st;
            pair->i = st;
            return pair;
        }
        {
            int trailing = scan_trailing_storage();

            if (trailing == TYPDEF || trailing == EXTERNAL) {   /* `const typedef int T;`, `const extern int g;` */
                decl_strip_storage = 1;
                dodeclare(trailing);
                decl_strip_storage = 0;
                lastst = st;
                pair->i = st;
                return pair;
            }
        }
        /* Ignore the register and auto keywords! */
        int leading = swallow(KW_REGISTER);
        int saw_auto = swallow(KW_AUTO);

        if ( saw_auto && !leading ) {       /* `auto x = 1;` is typed by its value */
            Token *next = tk_peek_kind_at_lptr() == TK_IDENT ? tk_peek(current_tokeniser, 1) : NULL;

            leading = next && next->kind != TK_ASSIGN;
        }

        /* Check to see if specified as static, and also for far and near */
        locstatic = swallow(KW_STATIC);
        if ( !locstatic && scan_trailing_storage() == LSTATIC ) {
            locstatic = 1;
            decl_strip_storage = 1;
        }

        node = label_ahead() ? NULL : declare_local(locstatic, leading);
        decl_strip_storage = 0;
        if ( node != NULL ) {
            lastst = st;
            pair->i = st;
            pair->node = node;
            return pair;
        }
        /* C23: `auto x = value;` takes the type of the value */
        if ( saw_auto && !locstatic && (node = declare_auto_local()) != NULL ) {
            lastst = st;
            pair->i = st;
            pair->node = node;
            return pair;
        }
        /* not a definition */
        attr_clear_pending();
        if (declared >= 0) {
            declared = 0;
        }
        st = -1;
        /* Phase L3c-12: dispatch on the tokeniser-classified next
           token rather than the legacy first-character switch. C
           keywords are TK_KEYWORD with a kw_id sub-kind, so the
           keyword arms collapse to a `switch (kw_id)`. Punctuators
           (`{`, `;`, `#`) and the `asm` identifier are handled in
           the secondary kind-switch when no keyword matched. */
        int kw = tk_peek_kw_at_lptr();
        switch (kw) {
        case KW_IFERROR:
            swallow(KW_IFERROR);
            pair->node = doiferror();
            st = STIF;
            break;
        case KW_IF:
            swallow(KW_IF);
            pair->node = doif();
            st = STIF;
            break;
        case KW_WHILE:
            swallow(KW_WHILE);
            strcpy(loop_name_next, named);
            pair->node = dowhile();
            st = STWHILE;
            break;
        case KW_DO:
            swallow(KW_DO);
            strcpy(loop_name_next, named);
            pair->node = dodo();
            st = STDO;
            break;
        case KW_DEFAULT:
            swallow(KW_DEFAULT);
            pair->node = dodefault();
            st = STDEF;
            break;
        case KW_FOR:
            swallow(KW_FOR);
            strcpy(loop_name_next, named);
            pair->node = dofor();
            st = STFOR;
            break;
        case KW_SWITCH:
            swallow(KW_SWITCH);
            strcpy(loop_name_next, named);
            pair->node = doswitch();
            st = STSWITCH;
            break;
        case KW_CASE:
            swallow(KW_CASE);
            pair->node = docase();
            st = STCASE;
            break;
        case KW_CONTINUE:
            swallow(KW_CONTINUE);
            pair->node = docont();
            ns();
            st = STCONT;
            break;
        case KW_RETURN:
            swallow(KW_RETURN);
            pair->node = doreturn(0);
            ns();
            st = STRETURN;
            break;
        case KW_RETURN_C:
            swallow(KW_RETURN_C);
            pair->node = doreturn(1);
            ns();
            st = STRETURN;
            break;
        case KW_RETURN_NC:
            swallow(KW_RETURN_NC);
            pair->node = doreturn(2);
            ns();
            st = STRETURN;
            break;
        case KW_BREAK:
            swallow(KW_BREAK);
            pair->node = dobreak();
            ns();
            st = STBREAK;
            break;
        case KW_GOTO:
            swallow(KW_GOTO);
            pair->node = dogoto();
            ns();
            st = STGOTO;
            break;
        case KW_STATIC_ASSERT:
            swallow(KW_STATIC_ASSERT);
            pair->node = dostaticassert();
            st = STASSERT;
            break;
        case KW_CRITICAL:
            swallow(KW_CRITICAL);
            pair->node = docritical();
            st = STCRITICAL;
            break;
        default:
            /* Not a keyword we dispatch on — try punctuator /
               non-keyword forms below. */
            break;
        }
        if (st == -1) {
            /* Non-keyword forms: opening brace, semicolon, #asm,
               and the bare `asm` identifier (not a C keyword in
               the sccz80 table). */
            TokenKind kind = tk_peek_kind_at_lptr();
            switch (kind) {
            case TK_LBRACE:
                cmatch('{');
                ++scope_block;
                pair->node = compound();
                st = lastst;
                break;
            case TK_SEMI:
                cmatch(';');
                st = lastst;
                break;
            case TK_HASH:
                if (match("#asm")) {
                    pair->node = doasm(0);
                    st = STASM;
                }
                break;
            case TK_IDENT:
                if (amatch("asm")) {
                    pair->node = doasmfunc(YES);
                    ns();
                    st = STASM;
                }
                break;
            default:
                break;
            }
        }
        if (st == -1) {
            /* identifier : statement is one statement. The label is
               not the whole body of if, while, do, or for. */
            pair->node = dolabel();

            if (pair->node != NULL) {
                if (label_ends_here()) {
                    /* Nothing follows the label in this statement. */
                    pending_loop_name[0] = 0;
                    st = STEXP;
                } else {
                    struct nodepair *rest;
                    array *stmts = array_init(NULL);

                    /* Labels stack: this one joins those already in front of the statement.
                       The chain uses the whole buffer. snprintf stops at the end. */
                    if (named[0]) {
                        char own[LOOPNAMES];
                        const char *tail;
                        size_t nlen, tlen, room;

                        snprintf(own, sizeof(own), "%s", pending_loop_name);
                        tail = own[0] ? own + 1 : "|";
                        nlen = strlen(named);
                        tlen = strlen(tail);
                        room = LOOPNAMES - 1;
                        if (nlen > room) nlen = room;
                        memcpy(pending_loop_name, named, nlen);
                        if (tlen > room - nlen) tlen = room - nlen;
                        memcpy(pending_loop_name + nlen, tail, tlen);
                        pending_loop_name[nlen + tlen] = 0;
                    }
                    rest = statement();

                    array_add(stmts, pair->node);
                    if (rest->node)
                        array_add(stmts, rest->node);
                    pair->node = ast_compound(stmts);
                    st = rest->i;
                    free(rest);
                }
            } else {
                int lit_before = litptr;
                pair->node = doexpr()->node;
                check_nodiscard(pair->node);
                ns();
                txt_note(pair, lit_before);
                st = STEXP;
            }
        }
    }
    lastst = st;
    pair->i = st;
    return (pair);
}


/* Whether a literal-only printf may become puts. puts costs library bytes of
   its own, so it pays only when the translation unit has no other use of the
   printf engine (or already calls puts). A prescan of the preprocessed text
   decides; when the text cannot be read (a pipe) the fold stays on. */
static int txt_puts_allowed = 1;

static int txt_is_call_ctx(int prev, const char *pw, size_t pwl)
{
    if (prev == 0) return 1;
    if (strchr(";{}):,=(?!&|", prev)) return 1;
    return pwl && ((pwl == 4 && !strncmp(pw, "else", 4))
                   || (pwl == 2 && !strncmp(pw, "do", 2))
                   || (pwl == 6 && !strncmp(pw, "return", 6)));
}

void txt_prescan(FILE *fp)
{
    txt_puts_allowed = 1;
    if (!fp || opt_disabled("printf-puts-scan")) return;
    long pos = ftell(fp);
    if (pos < 0 || fseek(fp, 0, SEEK_END) != 0) return;
    long size = ftell(fp);
    if (size <= 0 || size > (16L << 20) || fseek(fp, 0, SEEK_SET) != 0) {
        fseek(fp, pos, SEEK_SET);
        return;
    }
    char *buf = malloc((size_t)size + 1);
    size_t got = buf ? fread(buf, 1, (size_t)size, fp) : 0;
    fseek(fp, pos, SEEK_SET);
    if (!buf) return;
    buf[got] = 0;
    int complex = 0, has_puts = 0, prev = 0, bol = 1;
    char pw[48]; size_t pwl = 0;
    for (size_t i = 0; i < got; i++) {
        unsigned char c = (unsigned char)buf[i];
        if (c == '\n') { bol = 1; continue; }
        if (c == ' ' || c == '\t' || c == '\r') continue;
        if (bol && c == '#') {                 /* line marker / pragma */
            while (i < got && buf[i] != '\n') i++;
            bol = 1;
            continue;
        }
        bol = 0;
        if (c == '"' || c == '\'') {
            char q = (char)c;
            for (i++; i < got && buf[i] != q && buf[i] != '\n'; i++)
                if (buf[i] == '\\') i++;
            prev = q; pwl = 0;
            continue;
        }
        if (isalpha(c) || c == '_') {
            size_t b = i;
            while (i < got && (isalnum((unsigned char)buf[i]) || buf[i] == '_')) i++;
            size_t len = i - b;
            i--;
            static const char *fam[] = { "printf", "fprintf", "sprintf", "snprintf",
                "vprintf", "vfprintf", "vsprintf", "vsnprintf", NULL };
            int is_puts = len == 4 && !strncmp(buf + b, "puts", 4);
            int is_fam = 0;
            for (int k = 0; fam[k]; k++)
                if (strlen(fam[k]) == len && !strncmp(buf + b, fam[k], len)) is_fam = 1;
            if (is_fam || is_puts) {
                size_t j = i + 1;
                while (j < got && isspace((unsigned char)buf[j])) j++;
                if (j < got && buf[j] == '(' && txt_is_call_ctx(prev, pw, pwl)) {
                    if (is_puts) has_puts = 1;
                    else if (len != 6) complex = 1;       /* not plain printf */
                    else {
                        j++;
                        while (j < got && isspace((unsigned char)buf[j])) j++;
                        int lit_only = 0;
                        if (j < got && buf[j] == '"') {
                            int pct = 0;
                            while (j < got && buf[j] == '"') {
                                for (j++; j < got && buf[j] != '"' && buf[j] != '\n'; j++) {
                                    if (buf[j] == '\\') j++;
                                    else if (buf[j] == '%') pct = 1;
                                }
                                j++;
                                while (j < got && isspace((unsigned char)buf[j])) j++;
                            }
                            lit_only = !pct && j < got && buf[j] == ')';
                        }
                        if (!lit_only) complex = 1;
                    }
                }
            }
            pwl = len < sizeof pw ? len : 0;
            if (pwl) memcpy(pw, buf + b, pwl);
            prev = 'a';
            continue;
        }
        prev = c; pwl = 0;
    }
    free(buf);
    txt_puts_allowed = !complex || has_puts;
}

/* ---- literal-only printf / puts statements ----
   `printf("a\n");` becomes `puts("a");`, and adjacent literal-only calls merge
   into one. Only a call whose result is unused (an expression statement), whose
   format has no `%`, and whose callee is the library function. The merged text
   replaces the literals when they are the tail of the literal queue, so no
   orphan string is left behind. */
typedef struct {
    Node *node;
    int   start;     /* litq index of the literal's first byte */
    int   fresh;     /* appended by this statement, so it is the queue tail */
    int   before;    /* litptr before the statement */
    int   after;     /* litptr after the statement */
} TxtStmt;

static TxtStmt txt_cur;

#define TXT_MAX 400

static int txt_callee_ok(SYMBOL *sym, const char *name)
{
    return sym && !strcmp(sym->name, name) && !sym->func_defined
        && sym->storage != STATIK;
}

/* The lone call an expression statement wraps; NULL otherwise. */
static Node *txt_call(Node *stmt)
{
    if (!stmt || stmt->ast_type != AST_COMPOUND_STMT || !stmt->stmts
        || array_len(stmt->stmts) != 1)
        return NULL;
    return array_get_byindex(stmt->stmts, 0);
}

/* Text a literal-only printf/puts statement writes; 0 when `stmt` is not one. */
static int txt_text(Node *stmt, char *buf, int *start)
{
    Node *n = txt_call(stmt);
    if (!n || n->ast_type != AST_FUNC_CALL || !n->args || array_len(n->args) != 1)
        return 0;
    int isputs = txt_callee_ok(n->sym, "puts");
    if (!isputs && !txt_callee_ok(n->sym, "printf")) return 0;
    Node *a = array_get_byindex(n->args, 0);
    if (!a || a->ast_type != AST_STR_LIT) return 0;
    int off = (int)a->zval + 1;
    if (off < 1 || off >= litptr) return 0;
    const char *t = (const char *)litq + off;
    size_t len = strnlen(t, (size_t)(litptr - off));
    if (len >= TXT_MAX) return 0;
    if (!isputs && memchr(t, '%', len)) return 0;
    memcpy(buf, t, len);
    if (isputs) buf[len++] = '\n';
    buf[len] = 0;
    *start = off;
    return 1;
}

/* Make `stmt` write `full`: a puts call when it ends in a newline. */
static int txt_build(const char *full, Node *stmt, TxtStmt *st)
{
    int len = (int)strlen(full);
    int isputs = len > 0 && full[len - 1] == '\n' && txt_puts_allowed;
    SYMBOL *fn = findglb(isputs ? "puts" : "printf");
    if (!fn || !fn->ctype || fn->ctype->kind != KIND_FUNC) return 0;
    unsigned char tmp[TXT_MAX * 2 + 2];
    memcpy(tmp, full, (size_t)len);
    if (isputs) len--;
    tmp[len] = 0;
    int before = litptr;
    int32_t val;
    storeq(len + 1, tmp, &val);
    array *args = array_init(NULL);
    array_add(args, ast_str_lit((int)val));
    Node *old = txt_call(stmt);
    Node *n = ast_function_call(AST_FUNC_CALL, fn, fn->ctype, args);
    n->filename = old->filename;
    n->line = old->line;
    n->level = old->level;
    n->block = old->block;
    array_set_byindex(stmt->stmts, 0, n);
    st->node = stmt;
    st->start = (int)val + 1;
    st->fresh = litptr != before;
    st->before = before;
    st->after = litptr;
    return 1;
}

/* After an expression statement: remember it when it is a literal-only call,
   turning `printf("..\n")` into `puts("..")`. */
static void txt_note(struct nodepair *pair, int before)
{
    char buf[TXT_MAX + 2];
    int start;
    txt_cur.node = NULL;
    if (opt_disabled("printf-puts") || !txt_text(pair->node, buf, &start)) return;
    int isputs = !strcmp(txt_call(pair->node)->sym->name, "puts");
    int len = (int)strlen(buf);
    TxtStmt st = { pair->node, start, 0, before, litptr };
    st.fresh = start == before && litptr == before + len + 1 - isputs;
    if (!isputs && txt_puts_allowed && len > 0 && buf[len - 1] == '\n' && st.fresh) {
        litptr = before;                       /* retract the literal, rebuild */
        TxtStmt ns;
        if (!txt_build(buf, pair->node, &ns)) { litptr = st.after; return; }
        st = ns;
    }
    txt_cur = st;
}

/* Fold `cur` into the statement `prev` that precedes it; 1 when merged. */
static int txt_merge(TxtStmt *prev, TxtStmt *cur)
{
    char a[TXT_MAX + 2], b[TXT_MAX + 2];
    int sa, sb;
    if (!prev->fresh || cur->before != prev->after || litptr != cur->after
        || !(cur->after == prev->after || cur->fresh))
        return 0;
    if (!txt_text(prev->node, a, &sa) || !txt_text(cur->node, b, &sb)) return 0;
    if (strlen(a) + strlen(b) >= TXT_MAX) return 0;
    char full[TXT_MAX * 2 + 2];
    memcpy(full, a, strlen(a));
    strcpy(full + strlen(a), b);
    int keep = litptr;
    litptr = prev->before;
    TxtStmt ns;
    if (!txt_build(full, prev->node, &ns)) { litptr = keep; return 0; }
    ns.before = prev->before;
    *prev = ns;
    return 1;
}

/*
 *      Semicolon enforcer
 *
 * called whenever syntax requires a semicolon
 */
void ns(void)
{
    if (cmatch(';') == 0)
        errorfmt("Expected ';'",1);
}

/*
 *      Compound statement
 *
 * allow any number of statements to fall between "{}"
 */
Node *compound(void)
{
    SYMBOL* savloc;
    array  *array = array_init(NULL);

    if (ncmp == MAX_LEVELS)
        errorfmt("Maximum nesting level reached (%d)", 1, ncmp);

    int     savblock = current_block;

    savloc = locptr;
    declared = 0; /* may declare local variables */
    current_block = scope_block; /* numbered by statement() */
    ++ncmp; /* new level open */
    TxtStmt txt_prev = { NULL, 0, 0, 0, 0 };
    while (cmatch('}') == 0) {
        txt_cur.node = NULL;
        struct nodepair *pair = statement(); /* do one */
        if (txt_cur.node && txt_cur.node == pair->node) {
            if (txt_prev.node && array_len(array)
                && array_get_byindex(array, (int)array_len(array) - 1) == txt_prev.node
                && txt_merge(&txt_prev, &txt_cur))
                continue;
            txt_prev = txt_cur;
        } else {
            txt_prev.node = NULL;
        }
        array_add(array, pair->node);
    }
    --ncmp; /* close current level */
    current_block = savblock;
    sym_undecl_frame(array, savloc, lastst != STRETURN);

    sym_leave_scope(savloc); /* hide block locals; keep storage for the AST */
    declared = 0;
    return ast_compound(array);
}


/*
 *    "iferror" statement
 *    This is z88dk specific and is used to check for
 *    an error from a package call..highly non standard!
 *
 *    I sense getting into trouble with purists but trying
 *    to combine C and asm compactly and efficiently requires
 *     this sort of extension (much like return_c/_nc
 */
Node *doiferror(void)
{
    /* iferror is no longer supported — stub returning NULL. */
    statement();
    if (swallow(KW_ELSE) == 0) return NULL;
    statement();
    return NULL;
}   

/*
 *              "if" statement
 */
/*
 * C2y selection header (N3356): `( expr )`, `( declaration expr )` or `( simple-declaration )`, for if and
 * switch. The declaration is scoped to the whole statement, else branch included, like a `for` header.
 * selhdr_open() parses the declaration when there is one; selhdr_close() wraps the statement and leaves
 * the scope.
 */
typedef struct {
    SYMBOL *savedloc;
    int     savblock;
    int     scoped;
    int     simple;     /* `( simple-declaration )`: the declared object is the condition */
    SYMBOL *dsym;
    array  *arr;
} SelHdr;

static void selhdr_open(SelHdr *h)
{
    memset(h, 0, sizeof(*h));
    h->savedloc = locptr;
    h->savblock = current_block;
    h->arr = array_init(NULL);
    ++scope_block;
    current_block = scope_block;
    ++ncmp;
    decl_header_mode = 1;
    decl_header_simple = 0;
    Node *init = declare_local(0, 0);
    decl_header_mode = 0;
    if (init == NULL) {         /* an ordinary expression: no scope after all */
        --ncmp;
        --scope_block;
        current_block = h->savblock;
        return;
    }
    ext_check("selection-declarations", "c2y", "a declaration in an if or switch header");
    h->scoped = 1;
    h->simple = decl_header_simple;
    h->dsym = decl_header_sym;
    array_add(h->arr, init);
}

/* The declared object read as the condition: `if (int x = f())` tests x. */
static struct nodepair *selhdr_simple_cond(SelHdr *h)
{
    LVALUE lval;
    struct nodepair *pair = calloc(1, sizeof(*pair));

    if (primary_complit(&lval, h->dsym)) rvalue(&lval);
    pair->node = lval.node;
    pair->type = h->dsym->ctype;
    pair->i = -1;
    return pair;
}

static Node *selhdr_close(SelHdr *h, Node *stmt)
{
    if (!h->scoped) {
        array_free(h->arr);
        return stmt;
    }
    array_add(h->arr, stmt);
    --ncmp;
    current_block = h->savblock;
    sym_undecl_frame(h->arr, h->savedloc, 1);
    sym_leave_scope(h->savedloc);
    declared = 0;
    return ast_compound(h->arr);
}

Node *doif(void)
{
    int flab1;
    Node *cond = NULL, *strue = NULL, *sfalse = NULL;
    struct nodepair *pair;
    SelHdr h;

    flab1 = getlabel(); /* parser still allocates labels — useful for diagnostics */
    needchar('(');
    selhdr_open(&h);
    pair = h.simple ? selhdr_simple_cond(&h) : test(flab1, NO);
    cond = pair->node;
    needchar(')');
    strue = statement()->node;

    if (swallow(KW_ELSE) == 0)
        return selhdr_close(&h, ast_conditional(cond, strue, NULL));
    pair = statement();
    sfalse = pair->node;
    return selhdr_close(&h, ast_conditional(cond, strue, sfalse));
}

/*
 * perform expression (including commas)
 */
struct nodepair *doexpr(void)
{
    zdouble val;
    int    vconst;
    Type   *type_ptr;
    array  *arr = array_init(NULL);
    struct nodepair *pair;

    while (1) {
        pair = expression(&vconst, &val, &type_ptr);
        array_add(arr, pair->node);
        /* Phase L3c-8b: cmatch already routes through the tokeniser
           (L3c-5) — peek-and-consume in one shimmed call. */
        if (!cmatch(',')) {
            pair->type = type_ptr;
            pair->node = ast_compound(arr);
            return pair;
        }
    }
}

/*
 *      "while" statement
 */
Node *dowhile(void)
{
    WHILE_TAB wq;
    struct nodepair *pair;
    Node     *body;
    Node     *cond;
    array *arr = array_init(NULL);

    addwhile(&wq);
    pair = test(wq.exit, YES);
    cond = pair->node;
    pair = statement();
    body = pair->node;
    delwhile();
    array_add(arr, ast_label(wq.loop, NULL));
    array_add(arr, ast_conditional(cond, body, ast_jump(wq.exit, NULL)));
    array_add(arr, ast_jump(wq.loop, NULL));
    array_add(arr, ast_label(wq.exit, NULL));

    return ast_compound(arr);
}

/*
 * "do - while" statement
 */
Node *dodo(void)
{
    WHILE_TAB wq;
    int top;
    struct nodepair *pair;
    Node *body;
    array *arr = array_init(NULL);

    addwhile(&wq);
    top = getlabel();
    pair = statement();
    body = pair->node;
    needtoken("while");
    pair = test(wq.exit, YES);
    delwhile();
    ns();

    array_add(arr,ast_label(top, NULL));
    array_add(arr,body);
    array_add(arr,ast_label(wq.loop, NULL));    /* continue re-tests the condition */
    array_add(arr,ast_conditional(pair->node, ast_jump(top, NULL), NULL));
    array_add(arr,ast_label(wq.exit, NULL));

    return ast_compound(arr);
}

/*
 * "for" statement (zrin)
 */
Node *dofor(void)
{
    WHILE_TAB wq;
    int l_condition;
    struct nodepair *pair;
    Node *init = NULL;
    Node *cond = NULL;
    Node *incr = NULL;
    Node *body = NULL;
    array *arr = array_init(NULL);
    SYMBOL *savedloc;
    int savblock = current_block;

    addwhile(&wq);
    l_condition = getlabel();
    savedloc = locptr;

    needchar('(');
    ++scope_block;
    current_block = scope_block; /* the for scope is a block of its own: header, body and the loop's own code */
    ++ncmp;
    if (cmatch(';') == 0) {
        if ( (init = declare_local(0, 0)) == NULL ) {
            pair = doexpr();
            init = pair->node;
            ns();
        }
        (wqptr-1)->loop_symptr = locptr;
    }
    if (cmatch(';') == 0) {
        pair = test(wq.exit, NO);
        cond = pair->node;
        ns();
    }
    if (cmatch(')') == 0) {
        pair = doexpr();
        incr = pair->node;
        needchar(')');
    }
    pair = statement();
    body = pair->node;

    if ( init )
        array_add(arr, init);
    array_add(arr,ast_label(l_condition,NULL));
    array_add(arr,ast_conditional(cond, NULL, ast_jump(wq.exit,NULL)));
    if ( body )
        array_add(arr,body);
    array_add(arr,ast_label(wq.loop,NULL));
    if ( incr )
        array_add(arr,incr);
    array_add(arr,ast_jump(l_condition,NULL));
    array_add(arr,ast_label(wq.exit,NULL));

    sym_undecl_frame(arr, savedloc, 1);

    --ncmp;
    current_block = savblock;
    sym_leave_scope(savedloc); /* hide loop-scope locals; keep storage */
    declared = 0;
    delwhile();

    return ast_compound(arr);
}

/*
 * "switch" statement
 */
Node *doswitch(void)
{
    WHILE_TAB wq;
    int swact, swdef;
    SW_TAB *swnex, *swptr;
    Type   *switch_type;
    struct nodepair *pair, *sw_expr;
    array *arr = array_init(NULL);

    swact = swactive;
    swdef = swdefault;
    swnex = swptr = swnext;
    addwhile(&wq);
    (wqptr - 1)->loop = 0;
    needchar('(');
    SelHdr h;
    selhdr_open(&h);
    sw_expr = h.simple ? selhdr_simple_cond(&h) : doexpr();
    switch_type = sw_expr->type;
    needchar(')');
    swdefault = 0;
    swactive = 1;

    pair = statement();

    /* Collect dispatch cases into a local array — they belong inside
       the AST_SWITCH node so it can be processed end-to-end
       without peeking at siblings. */
    array *cases = array_init(NULL);
    while (swptr < swnext ) {
        array_add(cases, ast_switch_case(switch_type,
                                         ast_literal(switch_type, swptr->value),
                                         swptr->label));
        ++swptr;
    }
    int default_label = swdefault ? swdefault : wq.exit;

    array_add(arr, ast_switch(switch_type, sw_expr->node, pair->node,
                              cases, default_label, wq.exit));

    delwhile();
    swnext = swnex;
    swdefault = swdef;
    swactive = swact;

    return selhdr_close(&h, ast_compound(arr));
}

/*
 * "case" statement
 */
Node *docase(void)
{
    double value;
    Kind   valtype;
    if (swactive == 0)
        errorfmt("Not in switch", 0 );
    if (swnext > swend) {
        errorfmt("Too many cases", 0 );
        return NULL;
    }
    swnext->label = getlabel();
    constexpr(&value,&valtype, 1);
    if ( kind_is_decimal(valtype))
        errorfmt("Case label is not an integer constant", 1);
    if ( match("...") ) {
        /* GNU case range: `case 1 ... 5:` is a case for each value, all at one label. */
        double hi;
        Kind   hitype;
        int    label = swnext->label;
        long   v, lo = (long)value, top;

        ext_check("case-ranges", "gnu", "a case range");
        constexpr(&hi, &hitype, 1);
        if ( kind_is_decimal(hitype) )
            errorfmt("Case label is not an integer constant", 1);
        top = (long)hi;
        if ( top < lo ) {
            errorfmt("Empty case range", 0);
            top = lo;
        }
        if ( top - lo >= 256 ) {
            errorfmt("A case range may hold at most 256 values", 0);
            top = lo + 255;
        }
        for ( v = lo; v <= top; v++ ) {
            if ( swnext > swend ) {
                errorfmt("Too many cases", 0);
                break;
            }
            swnext->label = label;
            swnext->value = v;
            ++swnext;
        }
        needchar(':');
        return ast_label(label, NULL);
    }
    swnext->value = value;
    needchar(':');
    ++swnext;
    return ast_label((swnext-1)->label, NULL);
}

Node *dodefault(void)
{
    if (swactive) {
        if (swdefault)
            errorfmt("Multiple defaults", 0);
    } else
        errorfmt("Not in switch", 0 );
    needchar(':');
    swdefault = getlabel();
    return ast_label(swdefault, NULL);
}

/*
 *      "return" statement
 */
Node *doreturn(char type)
{
    (void)type;
    array *arr = array_init(NULL);
    /* Build the AST_RETURN node; the IR emits the conversion +
       epilogue. */
    if (endst() == 0) {
        struct nodepair *pair;
        zdouble val;
        int    vconst;
        Type   *type_ptr;

        while (1) {
            pair = expression(&vconst, &val, &type_ptr);
            if (currfn->ctype->return_type && currfn->ctype->return_type->isbool
                && type_ptr && !type_ptr->isbool && pair->node)
                pair->node = ast_to_bool(pair->node);
            array_add(arr, pair->node);
            if (!cmatch(',')) break;
        }
        check_pointer_conversion("Returning", currfn->ctype->return_type, type_ptr);
    }
    sym_undecl_frame(arr, STARTLOC, 0);
    return ast_return(array_len(arr) == 1 ? array_get_byindex(arr,0) : ast_compound(arr), currfn->ctype->return_type);
}



/*
 *      "break" statement
 */
/*
 * C2y named loops (N3355): `break name;` and `continue name;` leave or continue the enclosing loop (or, for
 * break, switch) that the label `name:` is directly in front of. Returns 1 when a name was given; *out is
 * its entry, or NULL after an error.
 */
static int named_target(WHILE_TAB **out, int loop_only)
{
    char sname[NAMESIZE];
    char key[NAMESIZE + 2];
    WHILE_TAB *p;

    *out = NULL;
    if (!symname(sname))
        return 0;
    ext_check("named-loops", "c2y", loop_only ? "a named continue" : "a named break");
    snprintf(key, sizeof(key), "|%s|", sname);
    for (p = wqptr; p > wqueue; ) {
        --p;
        if (strstr(p->name, key) == NULL)
            continue;
        if (loop_only && p->loop == 0)
            errorfmt("'%s' labels a switch, which `continue` cannot name", 0, sname);
        else
            *out = p;
        return 1;
    }
    errorfmt("No enclosing %s labelled '%s'", 0, loop_only ? "loop" : "loop or switch", sname);
    return 1;
}

Node *dobreak(void)
{
    WHILE_TAB* ptr;
    SYMBOL *sptr;
    array *arr = array_init(NULL);

    if (named_target(&ptr, 0)) {
        if (ptr == NULL)
            return NULL;
    } else if ((ptr = readwhile(wqptr)) == 0) /* see if any "whiles" are open */
        return NULL; /* no */

    sptr = locptr;
    while ( sptr != ptr->loop_symptr) {
        SYMBOL *ptr = sptr - 1;
        if ( ptr->storage != TYPDEF )
            array_add(arr, ast_undecl(ptr));
        --sptr;
    }
    array_add(arr,ast_jump(ptr->exit, NULL));

    return ast_compound(arr);
}

/*
 *      "continue" statement
 */
Node *docont(void)
{
    WHILE_TAB* ptr;
    SYMBOL *sptr;
    array *arr = array_init(NULL);

    if (named_target(&ptr, 1)) {
        if (ptr == NULL)
            return NULL;
    } else {
        /* see if any "whiles" are open */
        ptr = wqptr;
        while (1) {
            if ((ptr = readwhile(ptr)) == 0)
                return NULL;
            /* try again if loop is zero (that's a switch statement) */
            if (ptr->loop)
                break;
        }
    }
    sptr = locptr;
    while ( sptr != ptr->loop_symptr) {
        SYMBOL *ptr = sptr - 1;
        if ( ptr->storage != TYPDEF )
            array_add(arr, ast_undecl(ptr));
        --sptr;
    }

    array_add(arr,ast_jump(ptr->loop, NULL));

    return ast_compound(arr);
}

static Node *docritical(void)
{
    struct nodepair *pair;

    /* A nested statement is legal. A save CPU pushes one word per
       level. A flagless CPU keeps the outer di/ei or ipset/ipres
       and emits no inner pair. */
    pair = statement();
    return ast_critical(pair->node);
}

/* Tiny grow-on-append byte buffer used by the asm capture below.
   Lives only across one statement; freed once the strdup'd payload
   has been handed to ast_asm(). */
typedef struct asm_buf {
    char *data;
    int   len;
    int   cap;
} asm_buf;

static void asm_buf_init(asm_buf *b) { b->data = NULL; b->len = 0; b->cap = 0; }

static void asm_buf_grow(asm_buf *b, int extra)
{
    int need = b->len + extra + 1;
    if (need <= b->cap) return;
    int newcap = b->cap ? b->cap : 64;
    while (newcap < need) newcap *= 2;
    b->data = realloc(b->data, newcap);
    b->cap = newcap;
}

static void asm_buf_putc(asm_buf *b, char c)
{
    asm_buf_grow(b, 1);
    b->data[b->len++] = c;
    b->data[b->len] = 0;
}

static void asm_buf_puts(asm_buf *b, const char *s)
{
    int n = (int)strlen(s);
    asm_buf_grow(b, n);
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = 0;
}

/*
 *      asm()   statement
 *
 *      This doesn't do any label expansions - just chucks it out to
 *      the file, it might be useful for setting a value to machine
 *      code thing
 *
 *      If wantbr==YES then we need the opening bracket (called by
 *      itself)
 *
 *      Actually, this caution may be unneccesary because it is also
 *      dealt with as a function, we'll just have to see - i.e. maybe
 *      it doesn't have to be statement as well!
 *
 *      New: 3/3/99 djm
 *
 *      Captures the asm text into a buffer and hands it to ast_asm()
 *      so the IR emits it inline at the AST_ASM node. No direct
 *      outbyte/outstr — those would duplicate the emit.
 */

Node *doasmfunc(char wantbr)
{
    int  lastwasLF = 0;
    asm_buf buf;
    asm_buf_init(&buf);

    if (wantbr)
        needchar('(');

    asm_buf_putc(&buf, '\t');

    /* The asm body is one or more adjacent string literals; the
       tokeniser has already concat'd them and decoded all escapes.
       Walk the resulting payload byte-by-byte, re-indenting each
       new logical line with a leading TAB. */
    if (tk_peek_kind_at_lptr() != TK_STRING) {
        errorfmt("Expected string literal", 1);
    } else {
        Token *tok = tk_peek(current_tokeniser, 0);
        int span = tok->source_end - tok->source_start;
        for (int i = 0; i < tok->text_len; i++) {
            unsigned char c = (unsigned char)tok->text[i];
            if ( lastwasLF && c != '\t' ) {
                asm_buf_putc(&buf, '\t');
            }
            if (c == '\n' || c == '\r') {
                lastwasLF = 1;
                asm_buf_putc(&buf, '\n');
            } else {
                lastwasLF = 0;
                asm_buf_putc(&buf, c);
            }
        }
        lptr += span;
        tk_consume(current_tokeniser);
    }

    needchar(')');
    if ( !lastwasLF ) {
        asm_buf_putc(&buf, '\n');
    }
    Node *n = ast_asm(buf.data ? buf.data : "");
    free(buf.data);
    return n;
}

/*
 *      "asm" pseudo-statement (for #asm/#endasm)
 *      enters mode where assembly language statement are
 *      passed intact through parser
 */

Node *doasm(int file_scope)
{
    asm_buf buf;
    asm_buf_init(&buf);
    cmode = 0; /* mark mode as "asm" */

    while (1) {
        preprocess(); /* get and print lines */
        if (match("#endasm") || c_eof) {
            break;
        }
        asm_buf_puts(&buf, line);
        asm_buf_putc(&buf, '\n');
    }
    clear(); /* invalidate line */
    if (c_eof)
        errorfmt("Unterminated assembler code",1);
    cmode = 1; /* then back to parse level */
    /* File scope: there is no function body to hang an AST node on, so the
       node built here would simply be discarded by the caller — which is why
       a global `#asm` block vanished from the output. Emit the text straight
       out at `#endasm` instead. sccz80 accepts file-scope asm and 80cc did
       not, so this is a compatibility gap rather than a new feature.

       Keyed on the caller, not on `currfn == NULL`: currfn is not reset when a
       function finishes, so a second global block after the first function
       would still look like it was inside one. */
    if (file_scope) {
        if (buf.data) outstr(buf.data);
        free(buf.data);
        return NULL;
    }
    Node *n = ast_asm(buf.data ? buf.data : "");
    free(buf.data);
    return n;
}

static void set_section(char **dest_section) 
{
    char sname[NAMESIZE];

    if (symname(sname) == 0) {
        illname(sname);
        clear();
        return;
    }

    *dest_section = intern_section(sname);
}

/* #pragma statement */
void dopragma(void)
{
    blanks();
    if (amatch("codeseg"))
        set_section(&c_code_section);
    else if (amatch("constseg"))
        set_section(&c_rodata_section);
    else if (amatch("dataseg"))
        set_section(&c_data_section);
    else if (amatch("bssseg"))
        set_section(&c_bss_section);
    else if (amatch("initseg"))
        set_section(&c_init_section);
    else if (amatch("bank")) {
        Kind valtype;
        double val;
        char   buf[100];

        if ( constexpr(&val, &valtype, 1) ) {
            snprintf(buf,sizeof(buf),"CODE_%d",(int)val);
            c_code_section = intern_section(buf);
            snprintf(buf,sizeof(buf),"RODATA_%d",(int)val);
            c_rodata_section = intern_section(buf);
        }
    }else {
        warningfmt("unknown-pragmas","Unknown #pragma directive");
        clear();
    }
}

Node *dostaticassert(void)
{
    Kind   valtype;
    double val;
    double global_start;

    needchar('(');
    if (constexpr(&val,&valtype, 1) == 0) {
        val = 0;
    }
    if ( cmatch(',') ) {
        qstr(&global_start, NULL);
        needchar(')');
        if ( val == 0 ) {
            errorfmt("_Static_assert failed: '%s'",1,&glbq[(int)global_start]);
        }
        // Restore literal queue
        gltptr = global_start;
    } else {
        /* C23: the message is optional */
        needchar(')');
        if ( val == 0 ) {
            errorfmt("static_assert failed",1);
        }
    }

    return NULL;
}
