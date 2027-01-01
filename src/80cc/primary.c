/*
 *      Small C+ Compiler
 *      Split into parts djm 3/3/99
 *
 *      This part contains various routines to deal with constants
 *      and also finds variable names in the hash tables
 *
 *      $Id: primary.c,v 1.27 2016-11-25 19:46:20 dom Exp $
 */

#include "ccdefs.h"

/* __builtin_choose_expr(constant, a, b): the value is a or b according to the
   constant. Both are parsed; the other one is dropped. */
static int choose_expr(LVALUE *lval)
{
    double val = 0;
    Kind   valtype;
    LVALUE other;
    int    k, k2;

    needchar('(');
    if (constexpr(&val, &valtype, 1) == 0)
        errorfmt("__builtin_choose_expr needs a constant first argument", 1);
    needchar(',');
    memset(lval, 0, sizeof(LVALUE));
    memset(&other, 0, sizeof(LVALUE));
    k = heir1(lval);
    needchar(',');
    k2 = heir1(&other);
    needchar(')');
    if (val == 0) {
        *lval = other;
        return k2;
    }
    return k;
}

/* A compound literal is a hidden local: yield it as the lvalue a plain
   reference to that local would give. */
int primary_complit(LVALUE *lval, SYMBOL *ptr)
{
    memset(lval, 0, sizeof(LVALUE));
    lval->offset = 0;
    lval->symbol = ptr;
    lval->ltype = ptr->ctype;
    lval->val_type = lval->indirect_kind = ptr->type;
    lval->flags = ptr->flags;
    lval->ptr_type = KIND_NONE;
    if ( ptr->storage == LSTATIC || ptr->storage == STATIK )
        lval->node = ast_global_var(ptr, ptr->name);     /* a static compound literal */
    else
        lval->node = ast_local_var(ptr, ptr->name);
    if ( ispointer(lval->ltype) ) {
        lval->ptr_type = ptr->ctype->ptr->kind;
        lval->indirect_kind = lval->val_type = lval->ltype->kind;
    }
    if ( lval->ltype->kind == KIND_ARRAY || lval->ltype->kind == KIND_STRUCT ) {
        lval->ptr_type = lval->ltype->kind == KIND_ARRAY ? lval->ltype->ptr->kind : ptr->type;
        lval->val_type = KIND_PTR;
        return (0);
    }
    return (1);
}

/* [[deprecated]] functions and objects warn at each use */
static void note_deprecated(SYMBOL *ptr, const char *name)
{
    if (!ptr || !ptr->ctype || !(ptr->ctype->flags & DEPRECATED) || ptr == currfn)
        return;
    if (ptr->ctype->deprecated_msg)
        warningfmt("deprecated-declarations", "'%s' is deprecated: %s", name, ptr->ctype->deprecated_msg);
    else
        warningfmt("deprecated-declarations", "'%s' is deprecated", name);
}

/* Set by the `&` operator when its operand names a constant object, so that primary() keeps the object (an lvalue)
   instead of substituting its value. */
int primary_keep_object;

/* Find the symbol an identifier names, in the order primary() looks, when it is an integer object known to be a
   constant (constexpr, or an implicitly constexpr const, N3833). */
SYMBOL *find_const_object(const char *name)
{
    SYMBOL *ptr = find_visible(name);

    return ptr && ptr->constexpr_valid ? ptr : NULL;
}

/* findstc("__func__") also hits a file-scope object named st_<fn>___func__.
   That object is the predefined identifier only when it is a const char
   array of the function name. Any other shape is a different object.
   An in-scope local static of this name is the user's declaration.
   A file-scope object of exactly this shape is still adopted: the derived
   static name cannot tell it apart from the predefined identifier. */
static int func_predef_shape(SYMBOL *sym)
{
    char   fname[NAMESIZE * 2];
    Type  *arr;
    Type  *elem;
    size_t len;

    if (sym == NULL || sym->ctype == NULL || currfn == NULL)
        return 0;
    arr = sym->ctype;
    elem = arr->ptr;
    if (arr->kind != KIND_ARRAY || elem == NULL)
        return 0;
    if (elem->kind != KIND_CHAR || !elem->isconst || elem->isunsigned || elem->isbool)
        return 0;
    tk_demangle_ident(currfn->name, fname, sizeof fname);
    len = strlen(fname);
    return arr->len == (int)len + 1;
}

/* 1 when an existing symbol should be used instead of the predefined array. */
static int func_predef_adopted(char *sname)
{
    if (stc_named(sname))
        return 1;
    return func_predef_shape(findstc(sname));
}

/* Make lval the value of a constant integer object. Returns 0 when the object has to stay an object. */
static int const_object_value(LVALUE *lval, SYMBOL *ptr)
{
    if ( !ptr->constexpr_valid )
        return 0;
    if ( primary_keep_object ) {
        primary_keep_object = 0;
        return 0;
    }
    lval->symbol = NULL;
    lval->const_obj = ptr;
    lval->ltype = ptr->ctype;
    lval->val_type = ptr->ctype->kind;
    lval->indirect_kind = KIND_NONE;
    lval->is_const = 1;
    lval->const_val = (double)ptr->constexpr_val;
    lval->flags = FLAGS_NONE;
    lval->node = ast_literal(ptr->ctype, (zdouble)ptr->constexpr_val);
    return 1;
}

/* A file-scope object. A __banked one is named by its far address, so that everything
   done to it goes the way of an object behind a __far pointer. */
static Node *global_object(SYMBOL *ptr, const char *name)
{
    Node *node = ast_global_var(ptr, (char *)name);

    if ( (ptr->ctype->flags & FARACC) && ptr->ctype->kind != KIND_FUNC ) {
        node = ast_uop(OP_ADDR, node);
        node->type = make_pointer(ptr->ctype->kind == KIND_ARRAY ? ptr->ctype->ptr : ptr->ctype);
        node->type->kind = KIND_CPTR;
        node->type->size = 3;
    }
    return node;
}

int primary(LVALUE* lval)
{
    char sname[NAMESIZE];
    SYMBOL* ptr;
    int k;

    if (cmatch('(')) {
        array *comma_chain = NULL;
        while (1) {
            k = heir1(lval);
            if (cmatch(',')) {
                /* Comma operator: this expression's value is discarded
                   but its side effects must be preserved. An lvalue
                   operand is read here. The caller must not dereference
                   the compound that holds it. */
                if (k)
                    rvalue(lval);
                if (lval->node) {
                    if (comma_chain == NULL) comma_chain = array_init(NULL);
                    array_add(comma_chain, lval->node);
                    lval->node = NULL;
                }
                continue;
            }
            break;
        }
        needchar(')');
        if (comma_chain) {
            if (k)
                rvalue(lval);
            if (lval->node) {
                array_add(comma_chain, lval->node);
                lval->node = ast_compound(comma_chain);
            }
            /* The result is the last operand's value, already an rvalue.
               Earlier operands can have side effects, so this is not a
               constant expression. */
            lval->indirect_kind = KIND_NONE;
            lval->is_const = 0;
            return 0;
        }
        //if ( k == 1 && lval->cast_type) docast(lval, lval);
        return k;
    }

    memset(lval, 0, sizeof(LVALUE));

    if (symname(sname)) {
        if (strcmp(sname, "sizeof") == 0) {
            size_of(lval);
            return (0);
        } else if ( strcmp(sname, "_Generic") == 0 && rcmatch('(') ) {
            return generic_selection(lval);
        } else if ( (strcmp(sname, "_Static_assert") == 0 || (c_c23 && strcmp(sname, "static_assert") == 0))
                    && !findloc(sname) && !findstc(sname) && !findglb(sname) ) {
            /* C2y (N3715): static_assert is also an expression, of type
               void, so it can sit in a comma expression or be a _Generic
               controlling operand. The assertion itself is checked by
               dostaticassert() exactly as in declaration position. */
            dostaticassert();
            lval->ltype = type_void;
            lval->val_type = KIND_VOID;
            lval->ptr_type = KIND_NONE;
            lval->indirect_kind = KIND_NONE;
            lval->node = ast_literal(type_void, 0);
            return 0;
        } else if ( strcmp(sname, "_Countof") == 0 || strcmp(sname, "__countof__") == 0 ) {
            count_of(lval);
            return (0);
        } else if ( strcmp(sname, "_Alignof") == 0 || strcmp(sname, "__alignof__") == 0 ||
                    strcmp(sname, "__alignof") == 0 || (c_c23 && strcmp(sname, "alignof") == 0) ) {
            /* Nothing is padded for alignment, so every type has alignment 1 */
            size_of(lval);
            lval->const_val = 1;
            lval->node = ast_literal(lval->ltype, 1);
            return (0);
        } else if ( strcmp(sname, "__builtin_offsetof") == 0 ) {
            offset_of(lval);
            return(0);
        } else if ( strcmp(sname, "__builtin_types_compatible_p") == 0 ) {
            types_compatible_p(lval);
            return (0);
        } else if ( strcmp(sname, "__builtin_choose_expr") == 0 ) {
            return choose_expr(lval);
        } else if ( c_c23 &&
                    (strcmp(sname, "true") == 0 || strcmp(sname, "false") == 0 ||
                     strcmp(sname, "nullptr") == 0) &&
                    !findloc(sname) && !findstc(sname) && !findglb(sname) ) {
            /* C23 keyword constants. true/false are bool; nullptr is a null void
               pointer. */
            int isnull = sname[0] == 'n';
            lval->const_val = (sname[0] == 't');
            lval->is_const = 1;
            lval->flags = FLAGS_NONE;
            if ( isnull ) {
                lval->ltype = make_pointer(type_void);
                lval->ptr_type = KIND_VOID;
                lval->val_type = KIND_INT;
            } else {
                /* C23 6.4.4.6: `true` and `false` have type bool (a byte type here) */
                static Type bool_type = { KIND_CHAR, 1, 1, .len = 1, .isbool = 1 };

                lval->ltype = &bool_type;
                lval->val_type = KIND_CHAR;
            }
            lval->node = ast_literal(lval->ltype, lval->const_val);
            return 0;
        } else if ( strcmp(sname, "__func__") == 0 && currfn != NULL && ncmp > 0
                    && findloc(sname) == NULL && !func_predef_adopted(sname) ) {
            /* Append currfn->name (with trailing \0) to the literal
               queue; the IR emits the reference from the AST_STR_LIT node. */
            int32_t offs;
            char   fname[NAMESIZE * 2];
            size_t len;

            tk_demangle_ident(currfn->name, fname, sizeof fname);
            len = strlen(fname);
            storeq(len + 1, (unsigned char *)fname, &offs);
            lval->const_val = offs;
            lval->is_const = 0;
            /* C99 6.4.2.2: static const char __func__[] = "name"; sizeof and the element type are the array's */
            Type *const_char = CALLOC(1, sizeof(*const_char));

            *const_char = *type_char;
            const_char->isconst = 1;
            lval->ltype = make_array(const_char, (int32_t)len + 1);
            lval->ptr_type = KIND_CHAR;
            lval->val_type = KIND_PTR;
            lval->flags = FLAGS_NONE;
            lval->node = ast_str_lit(offs);
            return 0;
        } else if ( strcmp(sname, "__func__") == 0 && findloc(sname) == NULL && findstc(sname) == NULL
                    && findglb(sname) == NULL ) {
            /* Not in a function body: there is no __func__ to name (C99 6.4.2.2). */
            errorfmt("Unknown symbol: %s", 1, sname);
        } else if ((ptr = findloc(sname)) && !stc_shadows(sname, ptr->level)) {
            note_deprecated(ptr, sname);
            lval->offset = 0;
            lval->symbol = ptr;
            lval->ltype = ptr->ctype;
            lval->val_type = lval->indirect_kind = ptr->type;
            lval->flags = ptr->flags;
            lval->ptr_type = KIND_NONE;
            lval->node = ast_local_var(ptr, sname);
            if (const_object_value(lval, ptr))
                return (0);
            if ( ispointer(lval->ltype) ) {
                lval->ptr_type = ptr->ctype->ptr->kind;
                /* djm long pointers */
                lval->indirect_kind = lval->val_type = lval->ltype->kind;
            }
            
            if ( lval->ltype->kind == KIND_ARRAY || lval->ltype->kind == KIND_STRUCT ) {
                /* djm pointer? */
                lval->ptr_type = lval->ltype->kind == KIND_ARRAY ? lval->ltype->ptr->kind : ptr->type;
                lval->val_type = KIND_PTR;
                return (0);
            } else
                return (1);
        }
        /* djm search for local statics */
        ptr = findstc(sname);
        if (!ptr)
            ptr = findglb(sname);
        if (ptr && ptr->ctype ) {
            note_deprecated(ptr, sname);
            if (ptr->ctype->kind != KIND_FUNC && !(ptr->ctype->kind == KIND_PTR && ptr->ctype->ptr->kind == KIND_FUNC) ) {
                if (ptr->ident == ID_ENUM)
                    errorfmt("Unknown symbol: %s", 1, sname);
                lval->node = global_object(ptr, sname);
                /* constexpr integer object: usable in constant expressions */
                if (const_object_value(lval, ptr))
                    return (0);
                if (ptr->ctype->kind == KIND_ENUM) {
                    lval->symbol = NULL;
                    lval->ltype = type_int;
                    lval->val_type = KIND_INT;
                    lval->indirect_kind = KIND_NONE;
                    lval->is_const = 1;
                    lval->const_val = ptr->size;
                    lval->flags = FLAGS_NONE;
                    /* F2: lower enum-member references to AST_LITERAL
                       directly so constexpr()'s ast_fold_constants
                       traversal can fold expressions like
                       `enum E { A = 5, B = A + 1 }`. The previous
                       ast_global_var node would have blocked the
                       fold at the binop step. */
                    lval->node = ast_literal(type_int, (zdouble)ptr->size);
                    return (0);
                }
                lval->symbol = ptr;
                lval->ltype = ptr->ctype;
                lval->indirect_kind = KIND_NONE;
                lval->val_type = ptr->ctype->kind;
                lval->flags = ptr->flags;
                if ( ispointer(lval->ltype) ) {
                    lval->ptr_type = ptr->ctype->ptr->kind;
                }
                if (lval->ltype->kind != KIND_ARRAY && lval->ltype->kind != KIND_STRUCT ) {
                    return (1);
                }
                /* Handle arrays... */
                lval->indirect_kind = lval->ptr_type = ptr->type;
                if ( ispointer(lval->ltype) || lval->ltype->kind == KIND_ARRAY ) {
                    if ( ptr->ctype->flags & FARACC ) { lval->flags |= FARACC; }
                    lval->ptr_type = lval->ltype->ptr->kind;
                }
                return (0);
            } else {
                /* KIND_FUNC or pointer-to-FUNC: set lval->node so
                   callfunction() can stash the callee expression on
                   AST_FUNCPTR_CALL.callee. */
                lval->symbol = ptr;
                lval->ltype = ptr->ctype;
                lval->val_type = KIND_INT;
                lval->ptr_type = KIND_NONE;
                lval->indirect_kind = KIND_NONE;
                lval->node = global_object(ptr, sname);
                return 1;
            }
        } else {
            /* Check to see if we have a right bracket, if we don't assume
             * it's a function then we can break an awful lot of code, do it
             * this way and it's safer... we're not GNU after all!
             */
            if (!rcmatch('(')) {
                /* Undeclared identifier used as a value. sccz80 accepts this and
                   emits a reference to the assembler symbol, which the shipped
                   library relies on: libsrc's tms9918 driver reads
                   `_tms9918_sprite_attribute`, a PUBLIC declared only in
                   vdp_variables.asm and never in any C header. Treating it as
                   fatal left 80cc unable to build that code at all, so warn and
                   recover exactly as sccz80 does — an implicit `extern int`.
                   Silence with -Wno-implicit-variable-definition. */
                warningfmt("implicit-variable-definition",
                           "Implicit declaration of '%s', assuming extern int", sname);
                lval->symbol = addglb(sname, type_int, ID_VARIABLE, KIND_INT, 0, EXTERNAL);
                lval->ltype = type_int;
                lval->val_type = KIND_INT;
                lval->ptr_type = KIND_NONE;
                lval->indirect_kind = KIND_NONE;
                /* 80cc builds an AST, so the recovered symbol needs a node too
                   — sccz80's recovery stops at the lval fields. Without it
                   ir_build sees an operand-less expression ("OP_DEREF without
                   operand"). */
                lval->node = ast_global_var(lval->symbol, sname);
	            return(1);
            } else {
                /* assume it's a function we haven't seen yet */
                /* NB value set to 0 */
                int hint_void = strcmp(sname, "__builtin_unreachable") == 0
                             || strcmp(sname, "__builtin_assume") == 0;
                int hint = hint_void || strcmp(sname, "__builtin_expect") == 0;
                if (!hint)
                    warningfmt("implicit-function-definition", "Implicit definition of function '%s' it will return an int. Prototype it explicitly if this is not what you want.", sname);
                ptr = addglb(sname, hint_void ? default_function_with_type(sname, type_void)
                                              : default_function(sname), 0, KIND_INT, 0, STATIK);
                ptr->size = 0;
                ptr->flags |= c_use_r2l_calling_convention == YES ? 0 : SMALLC;
            }
        }
        lval->symbol = ptr;
        lval->ltype = ptr->ctype;
        lval->indirect_kind = KIND_NONE;
        lval->val_type = ptr->type ; /* Null function, always int */
        lval->flags = ptr->flags;
        return (0);
    }
    if (constant(lval)) {
        // lval->ltype is set by constant(), also sets up lval->node
        lval->symbol = NULL;
        lval->indirect_kind = KIND_NONE;
        return (0);
    } else {
        errorfmt("Invalid expression", 0);
        junk();
        return (0);
    }
}



/* Complains if an operand isn't int */
int intcheck(LVALUE* lval, LVALUE* lval2)
{
    if ( kind_is_decimal(lval->val_type)|| kind_is_decimal(lval2->val_type) ) {
        errorfmt("Operands must be integer types", 0);
        return -1;
    }
    return 0;
}


/*
 * If only one operand is KIND_DOUBLE, converts the other one to
 * KIND_DOUBLE.  Returns 1 if result will be KIND_DOUBLE
 *
 * Maybe should an operand in here for KIND_LONG?
 */
int widen_if_float(LVALUE* lval, LVALUE* lval2)
{
    /* Apply decimal promotion to lval / lval2 state (val_type, ltype) so
       later parser decisions pick the right widened type. The conversion
       itself is emitted from the AST (OP_CAST) by the IR. */
    if (kind_is_floating(lval2->val_type)) {
        if ( kind_is_floating(lval->val_type)) {
            if ( lval->val_type == KIND_DOUBLE) {
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
                return 1;
            }
        }
        if (lval->val_type != lval2->val_type ) {
            lval->val_type = lval2->val_type;
            lval->ltype = lval2->ltype;
        }
        return 1;
    } else if (kind_is_floating(lval->val_type)) {
        lval2->val_type = lval->val_type;
        lval2->ltype = lval->ltype;
        return 1;
    } else if ( kind_is_fixed(lval2->val_type) ) {
        if (lval->val_type != lval2->val_type ) {
            lval->val_type = lval2->val_type;
            lval->ltype = lval2->ltype;
        }
        return 1;
    } else if ( kind_is_fixed(lval->val_type) ) {
        lval2->val_type = lval->val_type;
        lval2->ltype = lval->ltype;
        return 1;
    }
    return 0;
}

void widenintegers(LVALUE* lval, LVALUE* lval2)
{
    /* Apply integer promotion to lval / lval2 state (val_type, ltype) so
       later parser logic sees the right widened type. The widening itself
       is emitted from the AST (OP_CAST) by the IR. */
    if (lval2->val_type == KIND_CARRY) {
        lval2->ltype = type_int;
        lval2->val_type = KIND_INT;
    }

    if (lval2->val_type == KIND_LONGLONG) {
        if (lval->val_type != KIND_LONGLONG) {
            lval->ltype = lval->ltype->isunsigned ? type_ulonglong : type_longlong;
            lval->val_type = KIND_LONGLONG;
        }
        return;
    }

    if (lval->val_type == KIND_LONGLONG) {
        if (lval2->val_type != KIND_LONGLONG ) {
            lval->ltype = lval->ltype->isunsigned ? type_ulonglong : type_longlong;
            lval->val_type = KIND_LONGLONG;
        }
        return;
    }

    if (lval2->val_type == KIND_LONG || lval2->val_type == KIND_CPTR) {
        if (lval->val_type != KIND_LONG && lval->val_type != KIND_CPTR) {
            if ( lval2->val_type == KIND_CPTR) {
            } else if ( lval->ptr_type != KIND_NONE || ispointer(lval->ltype) ) {
                /* Pointer or array plus a long index: the addition is 32-bit,
                   but the result stays a pointer so a following * can
                   dereference it. */
            } else if ( lval->ltype->isunsigned || lval2->ltype->isunsigned) {
                lval->ltype = type_ulong;
            } else {
                lval->ltype = type_long;
            }
            lval->val_type = KIND_LONG;
        } else if ( lval2->val_type == KIND_LONG) {
            if ( lval->ptr_type != KIND_NONE || ispointer(lval->ltype) ) {
                /* (p + long) + long: still a pointer */
            } else if ( lval->ltype->isunsigned || lval2->ltype->isunsigned) {
                lval->ltype = type_ulong;
            } else {
                lval->ltype = type_long;
            }
        }
        return;
    }

    if (lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR ) {
        if ( lval->val_type == KIND_LONG ) {
            if ( lval->ltype->isunsigned || lval2->ltype->isunsigned) {
                lval->ltype = type_ulong;
            } else {
                lval->ltype = type_long;
            }
        }
        return;
    }

    // Promote a char upto an int as necessary
    if ( lval->val_type == KIND_CHAR && lval2->val_type == KIND_INT ) {
        if ( lval->ltype->isunsigned || lval2->ltype->isunsigned ) {
            lval->ltype = type_uint;
        } else {
            lval->ltype = type_int;
        }
        lval->val_type = KIND_INT;
    }

    // Sign mismatch
    if ( lval->ltype->isunsigned != lval2->ltype->isunsigned ) {
        // Longs considered above
        if ( lval->ltype->kind == KIND_CHAR ) {
            lval->ltype = type_uchar;
        } else if ( lval->ltype->kind == KIND_INT ) {
            lval->ltype = type_uint;
        }
    }
}

/*
 * true if val1 -> int pointer or int array and
 * val2 not ptr or array
 */
int dbltest(LVALUE* lval, LVALUE* lval2)
{
    if (lval->ptr_type) {
        if (lval->ptr_type == KIND_CHAR)
            return (0);
        if (lval2->ptr_type)
            return (0);
        return (1);
    } else
        return (0);
}

/*
 * determine type of binary operation
 */
void result(LVALUE* lval, LVALUE* lval2)
{
    if (lval->ptr_type && lval2->ptr_type) {
        lval->ptr_type = KIND_NONE; /* ptr-ptr => int */
        if (lval->val_type == KIND_CPTR) {
            lval->val_type = KIND_LONG;
            lval->ltype = type_long;
        } else {
            lval->val_type = KIND_INT;
            lval->ltype = type_int;
        }
        lval->indirect_kind = KIND_NONE;
    } else {
        if (lval2->ptr_type) { /* int +- ptr => ptr */
            lval->symbol = lval2->symbol;
            lval->ltype = lval2->ltype;
            lval->indirect_kind = lval2->indirect_kind;
            lval->ptr_type = lval2->ptr_type;
        }
        /* An array operand carries its array type (`a + i`), but the sum is a
           pointer to the element, not the array: decay it here so `(a + i)->m`
           is a pointer member access and `sizeof(a + i)` is the pointer size. */
        if (lval->ptr_type && lval->ltype && lval->ltype->kind == KIND_ARRAY) {
            lval->ltype = make_pointer_at(lval->ltype->ptr, lval->node);
            lval->val_type = lval->ltype->kind;
        }
    }
}

/*
 * prestep - preincrement or predecrement lvalue
 */

/* Is `addr`, the tree of an lvalue, an address in far memory? A bare variable is not: it
   may hold a far pointer, but is itself near. A sum has no type yet while it is parsed. */
int is_far_address(Node *addr)
{
    if ( addr == NULL || addr->ast_type == AST_LOCAL_VAR || addr->ast_type == AST_GLOBAL_VAR )
        return 0;
    if ( (addr->ast_type == AST_FUNC_CALL || addr->ast_type == AST_FUNCPTR_CALL) && addr->type == addr->fntype )
        return 0;           /* the type of the function, perhaps itself in far memory */
    if ( addr->type == NULL && addr->ast_type == OP_ADD )
        return is_far_address(addr->left) || is_far_address(addr->right);
    if ( addr->type == NULL && addr->ast_type == OP_SUB )
        return is_far_address(addr->left) && !is_far_address(addr->right);
    return addr->type && addr->type->kind == KIND_CPTR;
}

/* A pointer to the `type` at `addr` */
Type *make_pointer_at(Type *type, Node *addr)
{
    Type *ptr = make_pointer(type);

    if ( is_far_address(addr) ) {
        ptr->kind = KIND_CPTR;
        ptr->size = 3;
    }
    return ptr;
}

/* `value` for an object of type `to`: a near pointer that becomes far is in bank 0 */
Node *near_to_far(Type *to, Type *from, Node *value)
{
    if ( value == NULL || from == NULL || to->kind != KIND_CPTR || is_far_address(value) )
        return value;
    if ( from->kind == KIND_PTR || from->kind == KIND_ARRAY || from->kind == KIND_INT || from->kind == KIND_CHAR )
        return ast_cast(to, value);
    return value;
}

static int is_fixed_address(Node *n)
{
    switch ( n->ast_type ) {
    case AST_LITERAL:
    case AST_GLOBAL_VAR:
    case AST_LOCAL_VAR:
        return 1;
    case OP_ADDR:
        return n->operand->ast_type == AST_GLOBAL_VAR;
    case OP_ADD:
        return is_fixed_address(n->left) && is_fixed_address(n->right);
    default:
        return 0;
    }
}

static Node *read_temp(SYMBOL *tmp)
{
    Node *node = ast_uop(OP_DEREF, ast_local_var(tmp, tmp->name));

    node->type = tmp->ctype;
    return node;
}

static Node *write_temp(SYMBOL *tmp, Node *value)
{
    Node *node = ast_binop(OP_ASSIGN, ast_local_var(tmp, tmp->name), value);

    node->type = tmp->ctype;
    return node;
}

/* An operator that reads and writes one object needs its address twice, evaluated
   once: `*addr` and `*again` are the two uses. Returns what to run first, or NULL. */
Node *split_address(Node **addr, Node **again)
{
    SYMBOL *tmp;
    Node   *first;

    if ( is_fixed_address(*addr) && (*again = ast_clone(*addr)) != NULL )
        return NULL;
    tmp = declare_temp_local(make_pointer_at(type_uchar, *addr));
    *again = *addr;
    if ( tmp == NULL )
        return NULL;
    first = write_temp(tmp, *addr);
    *addr = read_temp(tmp);
    *again = read_temp(tmp);
    return first;
}

/* `e` after `first`, if there is one */
Node *run_first(Node *first, Node *e)
{
    array *seq;

    if ( first == NULL )
        return e;
    seq = array_init(NULL);
    array_add(seq, first);
    array_add(seq, e);
    first = ast_compound(seq);
    first->type = e->type;
    return first;
}

/* Is `lval` updated by a read and a write written out: an object in far memory, a far
   pointer, 3 bytes, kept in near memory, or a bool or a bit-field whose address may be
   evaluated once only? A local variable has an operation of its own. */
int needs_split_update(LVALUE *lval)
{
    if ( is_far_address(lval->node) )
        return 1;
    if ( (lval->ltype->isbool || lval->ltype->bit_size > 0) && ast_has_side_effects(lval->node) )
        return 1;
    return lval->node && lval->ltype->kind == KIND_CPTR
           && !(lval->node->ast_type == AST_LOCAL_VAR && lval->node->sym->ctype->kind == KIND_CPTR);
}

/* ++ and -- written out as a load, a sum and a store: an object in far memory, a bit-field,
   which the step in place would treat as its whole storage unit, and a bool, whose result
   is 0 or 1 again. Returns 1 if it rewrote. */
static int step_rewrite(LVALUE *lval, int ast_type)
{
    int     add = (ast_type == OP_PRE_INC || ast_type == OP_POST_INC);
    int     post = (ast_type == OP_POST_INC || ast_type == OP_POST_DEC);
    Type   *type = lval->ltype, *whole = type;
    SYMBOL *old = NULL;
    Node   *target, *first, *value, *sum;

    if ( !needs_split_update(lval) && !type->isbool && type->bit_size <= 0 )
        return 0;
    if ( lval->symbol )
        lval->symbol->isassigned = YES;
    first = split_address(&lval->node, &target);
    rvalue(lval);
    value = lval->node;
    if ( type->bit_size > 0 )
        whole = type->isunsigned && type->bit_size == 16 ? type_uint : type_int;
    if ( post && (old = declare_temp_local(whole)) != NULL ) {
        first = run_first(first, write_temp(old, value));
        value = read_temp(old);
    }
    sum = ast_binop(add ? OP_ADD : OP_SUB, value,
                    ast_literal(type_int, ispointer(type) ? type->ptr->size : 1));
    if ( type->isbool )
        sum = ast_to_bool(sum);
    sum = ast_binop(OP_ASSIGN, target, sum);
    sum->type = type;
    lval->node = run_first(first, old ? run_first(sum, read_temp(old)) : sum);
    lval->is_const = 0;
    return 1;
}

void prestep(LVALUE* lval, int ast_type)
{
    if (heira(lval) == 0 && !const_object_lvalue(lval)) {
        needlval();
    } else {
        diagnose_const_modify(lval);
        if (lval->const_obj && lval->is_const)
            return;
        if (step_rewrite(lval, ast_type)) return;
        /* Wrap the lvalue in the pre-step uop and mark the symbol
           written; the IR emits the load/step/store. */
        lval->node = ast_uop(ast_type, lval->node);
        rvalue(lval);
        if (lval->symbol)
            lval->symbol->isassigned = YES;
    }
}

/*
 * poststep - postincrement or postdecrement lvalue
 */
void poststep(int k, LVALUE* lval, int ast_type)
{
    if (k == 0 && !const_object_lvalue(lval)) {
        needlval();
    } else {
        diagnose_const_modify(lval);
        if (lval->const_obj && lval->is_const)
            return;
        if (step_rewrite(lval, ast_type)) return;
        /* Wrap the lvalue in the post-step uop and mark the symbol
           written; the IR emits the load/step/store/un-step. */
        lval->node = ast_uop(ast_type, lval->node);
        rvalue(lval);
        if (lval->symbol)
            lval->symbol->isassigned = YES;
    }
}

/*
 * generate code to postincrement by n
 * no need to change for long pointers since we're going to have
 * memory pools..
 */
/* The walker emits the actual store from the OP_ASSIGN AST node;
   this hook exists for the const-write diagnostic + isassigned flag
   (used by the maybe-uninitialised warning in rvalue() below). */
/* The qualifier lives on the type. Initialisers do not call store, so a
   store here is an assignment. deref() clears the symbol, so *p and a[i] are
   seen on ltype only; a member of a const aggregate carries const on its
   type via qualify_member() in heirb(). */
/* A const object with a known value reaches the assignment code as a
   constant. Treat it as the lvalue it is so the store reports the const
   write rather than "Must be lvalue". */
int const_object_lvalue(LVALUE *lval)
{
    return lval->is_const && lval->const_obj && lval->ltype && lval->ltype->isconst;
}

void diagnose_const_modify(LVALUE *lval)
{
    const char *name = NULL;

    if ( lval->ltype == NULL || lval->ltype->isconst == 0 )
        return;
    if ( lval->symbol && lval->symbol->name[0] )
        name = lval->symbol->name;
    else if ( lval->const_obj && lval->const_obj->name[0] )
        name = lval->const_obj->name;
    if ( name )
        errorfmt("Attempt to modify const lvalue \'%s\'", 0, name);
    else
        errorfmt("Attempt to modify const lvalue", 0);
}

void store(LVALUE* lval)
{
    diagnose_const_modify(lval);
    if ( lval->symbol )
        lval->symbol->isassigned = YES;
}


static void load_lvalue(LVALUE *lval)
{
    /* C2y (N3481, Slay Some Earthly Demons XVI): the value of an lvalue of
       incomplete type other than an array is never needed, though its
       address can be (`&*p` on an incomplete struct pointer is fine, and
       casts to void are checked in heira). Reaching rvalue() means the
       value is needed here, so an incomplete struct/union lvalue is an
       error. Unevaluated operands (sizeof/typeof) never need the value. */
    if ( !unevaluated && lval->ltype && lval->ltype->kind == KIND_STRUCT
         && lval->ltype->tag && lval->ltype->tag->weak ) {
        errorfmt("lvalue of incomplete type '%s %s'", 1, lval->ltype->tag->isstruct ? "struct" : "union", lval->ltype->tag->name);
    }
    /* AST construction: wrap the lvalue's address in an OP_DEREF and
       stamp it with the storage type so the IR knows the load
       width — for member access the operand simplifies to
       `(+ (lv=p) offset)` whose own type is meaningless.
       The maybe-uninitialised warning fires here because rvalue() is
       the canonical "use this lvalue's value" hook.
       The IR emits the load from the AST. */
    lval->node = ast_uop(OP_DEREF, lval->node);
    lval->node->type = lval->ltype;
    if ( lval->symbol && lval->symbol->isassigned == NO ) {
        warningfmt("maybe-uninitialized","Variable '%s' may be used before initialisation", lval->symbol->name);
    }
    if (lval->cast_type) docast(lval, lval);
}

void rvalue(LVALUE* lval)
{
    load_lvalue(lval);
    /* C 6.3.1.1: an unsigned bit-field narrower than int is an int once it is read,
       as an int holds all its values. A 16-bit one stays unsigned. */
    if ( lval->ltype && lval->ltype->kind == KIND_INT && lval->ltype->isunsigned
         && lval->ltype->bit_size > 0 && lval->ltype->bit_size < 16 ) {
        lval->node = ast_cast(type_int, lval->node);
        lval->ltype = type_int;
    }
}

/* The value of the object an assignment operator writes back to. The tree stays the
   plain load, which says where the bit-field is. */
void rvalue_updated(LVALUE *lval)
{
    load_lvalue(lval);
}

#define CHECK(v, min, max) do { \
        if ( v < min || v > max ) warningfmt("limited-range","Value is out of range for assignment"); \
    } while (0)

void check_assign_range(Type *type, double const_value)
{
    Kind lhs_val_type = type->kind;
    int  factor = type->bit_size ? ((1 << type->bit_size) - 1) : 0xffff;
    /* Width of the signed minimum. A full int is 16 bits, a full char 8.
       -(32767 & factor) is one short of the two's-complement minimum. */
    int  bits = type->bit_size ? type->bit_size : (lhs_val_type == KIND_CHAR ? 8 : 16);
    int  smin = -(int)(1u << (bits - 1));

    if ( lhs_val_type == KIND_INT && !isutype(type) ) {
        CHECK(const_value, smin, (65535 & factor));
    } else if ( lhs_val_type == KIND_INT && isutype(type) ) {
        CHECK(const_value, 0, (65535 & factor));
    } else if ( lhs_val_type == KIND_CHAR && !isutype(type) ) {
        CHECK(const_value, smin, (255 & factor));
    } else if ( lhs_val_type == KIND_CHAR && isutype(type) ) {
        CHECK(const_value, 0, (255 & factor));
    }
}
#undef CHECK

/** 
 * \retval 1 - If constant true
 * \retval 0 - If constant false
 * \retval -1 - Not constant
 */
struct nodepair *test(int label, int parens)
{
    LVALUE lval={0};
    struct nodepair *pair = calloc(1,sizeof(*pair));
    
    if (parens)
        needchar('(');
    array *comma_chain = NULL;
    while (1) {
        if (heir1(&lval)) {
            rvalue(&lval);
        }
        if (cmatch(',')) {
            /* Comma operator: this expression's value is discarded
               but its side effects must be preserved in the AST. */
            if (lval.node) {
                if (comma_chain == NULL) comma_chain = array_init(NULL);
                array_add(comma_chain, lval.node);
                lval.node = NULL;
            }
            lval.is_const = 0;
        } else
            break;
    }
    if (comma_chain && lval.node) {
        array_add(comma_chain, lval.node);
        lval.node = ast_compound(comma_chain);
        /* A comma is not a constant: the discarded operands still run. */
        lval.is_const = 0;
    }
    if (parens)
        needchar(')');
    if (lval.is_const) { /* constant expression */
        if (lval.const_val) {
            /* true constant, perform body */
            pair->i = lval.const_val;
            pair->node = lval.node;
            return pair;
        }
        /* false constant, jump round body */
      //  gen_jp_label(label);
        pair->i = 0;
        pair->node = lval.node;
        return pair;
    }
    
    pair->node = lval.node;
    pair->i = -1;
    return pair;
}

/* Is the tree an address constant: a file-scope object, a function or a string
   literal, plus a byte offset? The parser has scaled every offset by its type. `addr`
   is set for the operand of `&`: there an object stands for its address, and elsewhere
   for its value, unless it is an array or a function. Asked before the tree is
   folded, as that makes `s.member + 0` look like `s`. */
static int address_constant(Node *n, int addr, ConstValue *out)
{
    if ( n == NULL )
        return 0;
    switch ( n->ast_type ) {
    case AST_GLOBAL_VAR: {
        Type *t = n->sym ? n->sym->ctype : NULL;

        if ( t == NULL || t->isfar || (!addr && t->kind != KIND_ARRAY && t->kind != KIND_FUNC) )
            return 0;
        out->sym = n->sym;
        out->off = 0;
        return 1;
    }
    case AST_STR_LIT:
        out->sym = NULL;
        out->off = (int32_t)n->zval;
        out->litlab = n->litlab;
        return 1;
    case OP_ADDR:
        return address_constant(n->operand, 1, out);
    case OP_DEREF:
        return addr && address_constant(n->operand, 0, out);
    case OP_CAST:           /* to another 16-bit type */
        return n->type && !n->type->isbool
            && (n->type->kind == KIND_PTR || n->type->kind == KIND_INT || n->type->kind == KIND_SHORT)
            && address_constant(n->operand, addr, out);
    case OP_ADD:
    case OP_SUB: {
        Node *base = n->left, *step = n->right ? ast_fold_constants(n->right) : NULL;

        if ( n->ast_type == OP_ADD && base && base->ast_type == AST_LITERAL ) {
            step = base;
            base = n->right;
        }
        if ( base == NULL || step == NULL || step->ast_type != AST_LITERAL )
            return 0;
        /* `struct + offset` is a member */
        if ( !address_constant(base, base->ast_type == AST_GLOBAL_VAR && base->sym && base->sym->ctype
                                     && base->sym->ctype->kind == KIND_STRUCT, out) )
            return 0;
        out->off += (n->ast_type == OP_SUB ? -1 : 1) * (int32_t)step->zval;
        return 1;
    }
    default:
        return 0;
    }
}

/* Parse an expression and evaluate it. CONST_NUMBER: a number, in full precision, as a
   64-bit literal does not fit a double (nor a long double, where that is one).
   CONST_ADDRESS: a symbol or a place in the string pool, plus an offset, which only the
   linker can finish. CONST_NONE: neither, and no error is given. */
int constexpr_value(ConstValue *out)
{
    zdouble valtemp;
    int     con;
    Type   *type;
    struct nodepair *pair = expression(&con, &valtemp, &type);
    Node   *folded;

    memset(out, 0, sizeof(*out));
    out->kind = type ? type->kind : KIND_NONE;
    out->tree = pair->node;
    out->type = type;
    if ( out->kind != KIND_STRUCT && address_constant(pair->node, 0, out) )
        return CONST_ADDRESS;

    /* Enum constants are literals already, and no constant context needs a value
       from another statement. */
    folded = ast_fold_constants(pair->node);
    if ( folded && folded->ast_type == AST_LITERAL ) {
        out->val = folded->zval;
        out->exact = (long double)folded->zval;
        out->ival = node_int_bits(folded);
        out->kind = folded->type ? folded->type->kind : KIND_INT;
        return CONST_NUMBER;
    }
    if ( ast_eval_decimal_exact(pair->node, &out->exact) ) {
        out->val = (zdouble)out->exact;
        out->kind = type ? type->kind : KIND_DOUBLE;
        out->decimal_only = 1;
        return CONST_NUMBER;
    }
    return CONST_NONE;
}

/* A constant number, or an error if `flag`. `exactval` is for a caller that can take a
   decimal the folder leaves alone. */
int constexpr_z_exact(zdouble *val, uint64_t *ival, Kind *type, int flag,
                      long double *exactval)
{
    ConstValue cv;
    int        ok = constexpr_value(&cv) == CONST_NUMBER && (exactval || !cv.decimal_only);

    if ( !ok ) {
        if ( flag )
            errorfmt("Expecting constant expression", 0);
        memset(&cv, 0, sizeof(cv));
        cv.kind = KIND_INT;
    }
    *val = cv.val;
    if ( exactval ) *exactval = cv.exact;
    if ( ival ) *ival = cv.ival;
    *type = cv.kind;
    return ok;
}

int constexpr_z(zdouble *val, Kind *type, int flag)
{
    return constexpr_z_exact(val, NULL, type, flag, NULL);
}

int constexpr(double *val, Kind *type, int flag)
{
    zdouble z = 0;
    int r = constexpr_z(&z, type, flag);
    *val = (double)z;
    return r;
}

/*
 * scale constant value according to type
 */
void cscale(Type *type, int* val)
{
    if ( type->size == -1 || ispointer(type)) { 
        // It's an array of unknown length
        *val *= type->ptr->size / type->ptr->len;
        return;
    }
    *val *= type->size / type->len;
}


/**
 * \param lval - The lval that holds the cast informatino
 * \param dest_lval - The lvalue that will be changed
 */
int docast(LVALUE* lval, LVALUE *dest_lval)
{
    /* Wrap the cast target with an OP_CAST AST node, fold
       the constant value through the narrowing-cast, then update the
       destination lval state (ltype / val_type / ptr_type /
       indirect_kind) to reflect the cast target. The IR emits the
       conversion from the OP_CAST node. */
    if ( lval->cast_type->isbool ) {
        /* (bool)x is 0 or 1, not the low byte of x */
        dest_lval->node = ast_cast(lval->cast_type, ast_to_bool(dest_lval->node));
        if ( dest_lval->is_const )
            dest_lval->const_val = dest_lval->const_val != 0;
    } else {
        dest_lval->node = ast_cast(lval->cast_type, dest_lval->node);
    }

    if ( kind_is_integer(lval->cast_type->kind) && dest_lval->is_const) {
        int64_t val = dest_lval->const_val;
        if ( lval->cast_type->kind < dest_lval->val_type) {
            if ( lval->cast_type->kind == KIND_INT ) {
                dest_lval->const_val = lval->cast_type->isunsigned ? (uint16_t)(val & 0xffff) : (int16_t)(val & 0xffff);
            } else if ( lval->cast_type->kind == KIND_CHAR) {
                dest_lval->const_val = lval->cast_type->isunsigned ? (uint8_t)(val & 0xff) : (int8_t)(val & 0xff);
            } else if ( lval->cast_type->kind == KIND_LONG) {
                dest_lval->const_val = lval->cast_type->isunsigned ? (uint32_t)(val & 0xffffffff) : (int32_t)(val & 0xffffffff);
            }
        }
    }

    dest_lval->ltype = lval->cast_type;
    dest_lval->val_type = dest_lval->ltype->kind;
    lval->cast_type = NULL;
    dest_lval->ptr_type = KIND_NONE;
    if ( ispointer(dest_lval->ltype) ) {
        dest_lval->ptr_type = dest_lval->ltype->ptr->kind;
        dest_lval->indirect_kind = dest_lval->val_type = dest_lval->ltype->kind;
    }
    return (1);
}

/*
 * Check whether a type is unsigned..
 */

int ulvalue(LVALUE* lval)
{
    return isutype(lval->ltype);
}
