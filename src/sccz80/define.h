/*      Define system dependent parameters
 *
 * $Id: define.h,v 1.18 2016-09-19 09:17:50 dom Exp $
 */


 #ifndef DEFINE_H
 #define DEFINE_H

 #include "uthash.h"
 #include "utstring.h"


#define MALLOC(x)   malloc(x)
#define CALLOC(x,y) calloc(x,y)
#define REALLOC(x,y) realloc(x,y)
#define STRDUP(x) strdup(x)
#define FREENULL(x) do { if  (x != NULL ) { free(x); x = NULL; } } while (0)

/*      Stand-alone definitions                 */

#define NO              0
#define YES             1

/* Maximum size of the mantissa, write_double_queue() doesn't respect this yet */
#define MAX_MANTISSA_SIZE  7

/*      System wide name size (for symbols)     */

#if defined(__MSDOS__) && defined(__TURBOC__)
 #define NAMESIZE 33
#else
 #define NAMESIZE 127
#endif


/*      Define the symbol table parameters      */



#if defined(__MSDOS__) && defined(__TURBOC__)
#define NUMLOC          33
#else
#define NUMLOC          512
#endif
#define STARTLOC        loctab
#define ENDLOC          (STARTLOC+NUMLOC)

typedef enum {
    MODE_NONE,
    MODE_TYPEDEF,
    MODE_EXTERN,
    MODE_CAST
} decl_mode;



typedef enum {
    KIND_NONE,
    KIND_VOID,
    KIND_CHAR,
    KIND_SHORT,
    KIND_INT,
    KIND_LONG,
    KIND_FLOAT,
    KIND_DOUBLE,
    KIND_ARRAY,
    KIND_PTR,
    KIND_CPTR,
    KIND_STRUCT, /* 11 */
    KIND_FUNC,
    KIND_ELLIPSES,
    KIND_PORT8,
    KIND_PORT16,
    KIND_ENUM,
    KIND_CARRY,
    KIND_FLOAT16,
    KIND_LONGLONG,
    KIND_ACCUM16,
    KIND_ACCUM32,
} Kind;

#define kind_is_fixed(x)  ( (x) == KIND_ACCUM16 || (x) == KIND_ACCUM32)
#define kind_is_floating(x)  ( (x) == KIND_DOUBLE || (x) == KIND_FLOAT16)
#define kind_is_integer(k) ( k == KIND_CHAR || k == KIND_INT || k == KIND_SHORT || k == KIND_LONG || k == KIND_LONGLONG )

#define kind_is_decimal(x)  ( kind_is_floating(x) || kind_is_fixed(x) )


#define get_decimal_type(k,us) (k == KIND_ACCUM16 ? us ? type_uaccum16 : type_accum16 \
            : k == KIND_ACCUM32 ? us ? type_uaccum32 : type_accum32 \
            : (k == KIND_DOUBLE || k == KIND_FLOAT) ? type_double : type_float16)

typedef struct {
    size_t    size;
    void    **elems;
    void    (*destructor)(void *);
} array;

typedef struct type_s Type;



struct type_s {
    Kind      kind;
    int       size;
    char      isunsigned;
    char      explicitly_signed;  // Set if "signed" in type definition
    char      isconst;
    char      isfar;  // Valid for pointers/array
    char      isvolatile;
    char      isshort;    /* declared short: same width as int, distinct for _Generic */
    char      isbool;     /* _Bool: KIND_CHAR, size 1, unsigned; a store becomes 0 or 1 */
    char      name[NAMESIZE];
    char     *namespace; // Which namespace is this object in

    Type     *ptr;   // For array, or pointer
    int       len;   // Length of the array

    int32_t   value; // For enum, goto position, short call value
    char     *enum_tag; // An enum, and every object of it: the enum's key, F<file>$<tag>

    // bitfields
    int       bit_offset;
    int       bit_size;

    // Structures
    Type   *tag;     // Reference to the structure type
    array    *fields; // Fields within the structure (Type)
    size_t    offset;  // Offset to the member
    char      weak;
    char      isstruct;

    // Function
    Type    *return_type;
    array    *parameters; // (Type)
    uint32_t  flags;        // Fast call etc
    struct {
        char  hasva;
        char  oldstyle;      // No arguments explicitly listed
        char  explicit_conv; /* A calling-convention keyword was written */
        int   params_offset;
        int       interrupt;  // IRQ number?
        uint8_t  shortcall_rst;
        uint16_t shortcall_value;
        uint16_t hlcall_module;
        uint16_t hlcall_addr;
    } funcattrs;

    UT_hash_handle hh;
};

extern Type *type_void, *type_carry, *type_char, *type_uchar, *type_bool, *type_int, *type_uint, *type_long, *type_ulong, *type_double, *type_float16, *type_longlong, *type_ulonglong;
extern Type *type_accum16, *type_accum32;
extern Type *type_uaccum16, *type_uaccum32;

enum ident_type {
        ID_VARIABLE = 1,
        ID_MACRO,
        ID_GOTOLABEL,
        ID_ENUM
    };


enum storage_type {
    STATIK,        /* Implemented in this file, export */
    STKLOC,        /* On the stack */
    EXTERNAL,      /* External to this file */
    LSTATIC,       /* Static to this file */
    TYPDEF
};


/* Symbol flags, | against each other */
enum symbol_flags {
        FLAGS_NONE = 0,
    //    UNSIGNED = 1,
    //    FARPTR = 0x02,
        FARACC = 0x04,
        FASTCALL = 0x08,      /* for certain lib calls only */
        CALLEE = 0x40,        /* Called function pops regs */
        LIBRARY = 0x80,       /* Lib routine */
        SAVEFRAME = 0x100,    /* Save framepointer */
        SMALLC = 0x200,       /* L->R calling order */
        FLOATINGDECL = 0x400, /* For a function pointer, the calling convention is floating */
        NAKED = 0x800,        /* Function is naked - don't generate any code */
        CRITICAL = 0x1000,    /* Disable interrupts around the function */
        SDCCDECL = 0x2000,    /* Function uses sdcc convention for chars */
        SHORTCALL = 0x4000,   /* Function uses short call (via rst) */
        SHORTCALL_HL = 0x8000,   /* Use ld HL,$addr style of shortcall */
        BANKED = 0x10000,      /* Call via the banked_call function */
        HL_CALL = 0x20000,    /* Call via ld hl, (module) call (addr) */
        INTERRUPT = 0x40000,   /* Function is used for interrupts */
        ASSIGNED_ADDR = 0x80000, /* Symbol has been assigned an address */
        NONBANKED = 0x100000,       /* Symbol is in HOME section */
};



/*      Define symbol table entry format        */

typedef struct symbol_s SYMBOL;


struct symbol_s {
        char name[NAMESIZE] ;
        enum ident_type ident;
        Kind type;
        Type *ctype;                     /* Type of this symbol */
        enum storage_type storage ;       /* STATIK, STKLOC, EXTERNAL */
        union xx  {          /* offset has a number of interpretations: */
                int i ;      /* local symbol:  offset into stack */
                             /* struct member: offset into struct */
                             /* global symbol: FUNCTION if symbol is                                 declared fn  */
                             /* or offset into macro table, else 0 */
                SYMBOL *p ;  /* also used to form linked list of fn args */
        } offset ;
        char  declared_location[1024];  /* Where it was declared, this will truncated with a silly long path */
        char  *bss_section;      /* Section that this symbol is in */
        int  more ;          /* index of linked entry in dummy_sym */
        char tag_idx ;       /* index of struct tag in tag table */
        int  size ;          /* djm, storage reqd! */
        char isconst;        /* Set if const, affects the section the data goes into */
        char isassigned;     /* Set if we have assigned to it once */
        char initialised;    /* Initialised at compile time */
        char implicit_func;  /* 1: C99 __func__ bytes not emitted yet. 2: emitted. */
        char implicit_decl;  /* 1: symbol was created by an implicit function call */
        char func_defined;   /* The function has been defined */
        enum symbol_flags flags ;         /* djm, various flags:
                                bit 0 = unsigned
                                bit 1 = far data/pointer
                                bit 2 = access via far methods
                              */
        int level;           /* Compound level that this variable is declared at */
        int scope_block;     /* Scope block throughout file? */
        int crit_marks;      /* Critical depth at a goto label */
        int crit_sp;         /* SP of the innermost __critical there */
        SYMBOL *name_link;   /* Next label naming the same loop or switch */
        UT_hash_handle  hh;

};


typedef struct namespace_s namespace;

struct namespace_s {
    char        *name;
    SYMBOL      *bank_function;
    namespace   *next;
};







/* switch table */

#define NUMCASE 512

/* Statement __critical cannot nest. Four covers a critical function
   plus the statement, with room to spare. */
#define CRITICAL_MARKS 4

typedef struct switchtab_s SW_TAB;

struct switchtab_s {
        int label ;             /* label for start of case */
        int64_t value ;         /* value associated with case */
        int sp ;                /* compiler SP at that label */
        int crit ;              /* critical depth at that label */
} ;


/*      Define the "while" statement queue      */

#define NUMWHILE        100
#define WQMAX           wqueue+(NUMWHILE-1)
typedef struct whiletab_s WHILE_TAB;

struct whiletab_s {
        int sp ;                /* stack pointer */
        int loop ;              /* label for top of loop */
        int exit ;              /* label at end of loop */
        int crit ;              /* critical depth at entry */
        SYMBOL *names ;         /* labels on this loop or switch */
} ;

#define NUMGOTO         100

typedef struct gototab_s GOTO_TAB;

struct gototab_s {
        int     sp;             /* Stack pointer to correct to */
        int     crit;           /* Critical depth at the goto  */
        int     mark[CRITICAL_MARKS]; /* SP of each open level */
        SYMBOL *sym;            /* Pointer to goto label       */
        int     lineno;         /* line where goto was         */
        int     next;           /* Link to next in goto chain  */
        int     label;          /* Literal label               */
};



/*      Define the literal pool                 */

#if defined(__MSDOS__) && defined(__TURBOC__)
 #define LITABSZ 950
#else
 #define LITABSZ 49152
#endif
#define LITMAX  LITABSZ-1

/*      For the function literal queues... */
#if defined(__MSDOS__) && defined(__TURBOC__)
 #define FNLITQ 5000
#else
 #define FNLITQ 49152
#endif
#define FNMAX FNLITQ-1

/*      Define the input line                   */

#define LINESIZE        65536
#define LINEMAX         (LINESIZE-1)
#define MPMAX           LINEMAX

/*  Output staging buffer size */

#define STAGESIZE       7000
#define STAGELIMIT      (STAGESIZE-1)

/*      Define statement types (tokens)         */

#define STIF            1
#define STWHILE         2
#define STRETURN        3
#define STBREAK         4
#define STCONT          5
#define STASM           6
#define STEXP           7
#define STDO            8
#define STFOR           9
#define STSWITCH        10
#define STCASE          11
#define STDEF           12
#define STGOTO          13
#define STCRITICAL      14
#define STASSERT        15


/* Maximum number of (non fatal) errors before we quit */
#define MAXERRORS 10

/* Maximum number of nested compound statements */
#define MAX_LEVELS 100

/* Parentheses and calls are separate. A shared ceiling of 100 rejected
   valid parenthesis nests and never fired on the call nest that hangs.
   17 calls still compile. A deeper call nest gets slow, and 21 hangs.
   1900 parentheses stay below the crash near 2000. */
#define MAX_PAREN_LEVELS 1900
#define MAX_CALL_LEVELS  17

/* Brace-less if/while and a cast or unary chain each take a C stack
   frame. A flat else-if is one frame per arm. 10000 is still far below
   the stack. The unary count includes the expression frame around a
   parenthesis, so it sits two above the parenthesis ceiling. */
#define MAX_STMT_LEVELS  10000
#define MAX_UNARY_LEVELS (MAX_PAREN_LEVELS + 2)




/* Defines for debugging */

#define DBG_CAST1 1
#define DBG_CAST2 2

#define DBG_ARG1  11
#define DBG_ARG2  12
#define DBG_ARG3  13

#define DBG_GOTO  14

#define DBG_FAR1  21
#define DBG_ALL   99

#define Z80ASM_PREFIX "_"
// Prefix used for ticalc style banked call
#define BANKED_SYMBOL_PREFIX "__banked_import_"

// Styles of banked call
#define BANKED_STYLE_REGULAR 1
#define BANKED_STYLE_TICALC  2


#define CPU_Z80      1
#define CPU_Z180     2
#define CPU_R2KA     4
#define CPU_R3K      8
#define CPU_Z80N     16
#define CPU_8080     32
#define CPU_8085     64
#define CPU_GBZ80    128
#define CPU_EZ80_Z80 256
#define CPU_R4K      512
#define CPU_R6K      1024
#define CPU_KC160    2048
#define CPU_KR580VM1 4096
#define CPU_R800     8192

#define CPU_RABBIT (CPU_R2KA|CPU_R3K|CPU_R4K|CPU_R6K)

#define IS_8080() (c_cpu == CPU_8080 )
#define IS_8085() (c_cpu == CPU_8085 )
/* KR580VM1: an 8080 superset - no CB set, no IX/IY, no exx - so it belongs
   with the 8080 family for every "not a z80" gate. */
#define IS_KR580VM1() (c_cpu == CPU_KR580VM1)
/* The 8080's LIMITS, which the VM1 shares even though it adds instructions of
   its own: no CB rotate/shift set, and none of the 8085's extended ops (RDEL,
   ARHL, DSUB...). Codegen that asks `IS_8080()` to mean "the cpu that has to
   do this the long way" wants THIS - a bare IS_8080() sends the VM1 down a
   path emitting `rl e` / `srl l` / `sra hl`, which it cannot execute. */
#define IS_8080_CLASS() (IS_8080() || IS_KR580VM1())
#define IS_808x() (c_cpu == CPU_8080 || c_cpu == CPU_8085 || c_cpu == CPU_KR580VM1)
#define IS_GBZ80() (c_cpu == CPU_GBZ80)
/* Rabbit keeps the old priority in IP. The 8080, the VM1 and the gbz80
   cannot read the enable flag. Every other cpu can save it on the stack. */
#define CPU_KEEPS_INT_STATE() (!((c_cpu) & CPU_RABBIT) && !IS_8080_CLASS() && !IS_GBZ80())
#define IS_Z80N() (c_cpu == CPU_Z80N)
#define IS_EZ80() (c_cpu == CPU_EZ80_Z80)
#define IS_KC160() (c_cpu == CPU_KC160)
#define IS_R800() (c_cpu == CPU_R800)

/* Popping an ARBITRARY stack word into AF is harmless - it lands in the flags
   and nothing else. NOT on the KR580VM1: its POP PSW loads MF, the data-bank
   select (PSW bit 3), so a word popped to discard it switches the bank and
   every later data access reads the other 64K. The Russian instruction-set
   document is explicit - POP PSW is the one data-transfer instruction that
   touches the flags, and its table lists MF among them. A push/pop pair is
   still fine: MF pushed is MF popped. */
#define CPU_POP_AF_IS_SAFE() (!IS_KR580VM1())



#define INLINE_ALL   255

struct parser_stack;

struct parser_stack {
    FILE *sinput;
    char sline[LINESIZE]; /* copy of line when swapping out */
    int  slptr;           /* copy of the save line pointer when swapping out */
    int  slineno;
    struct parser_stack *next;
};



typedef struct lvalue_s LVALUE;

struct lvalue_s {
        SYMBOL *symbol ;                /* symbol table address, or 0 for constant */
        Type   *ltype;
        Kind indirect_kind;             /* type of indirect object, 0 for static object */
        Kind ptr_type ;                 /* type of pointer or array, 0 for other idents */
        int is_const ;                  /* true if constant expression */
        zdouble const_val ;             /* value of constant expression (& other uses) */
        uint64_t int_const_val;         /* exact integer constant bits */
        unsigned char int_const_valid;  /* const_val was parsed as integer */
        unsigned char hex_valid;        /* unmodified hexadecimal float */
        unsigned char hex_sign;         /* 1 when that literal is negative */
        int hex_exp;                    /* unbiased power of a [0.5, 1) significand */
        uint64_t hex_sig;               /* bit 63 is the leading 1; 0 is zero */
        void (*binop)(LVALUE *lval) ;   /* function address of highest/last binary operator */
        char *stage_add ;               /* stage addess of "oper 0" code, else 0 */
        Type *stage_add_ltype;          /* Type at stage_add being set */
        Kind val_type ;                 /* type of value calculated */
	    Kind oldval_kind;               /* What the valtype was */
        enum symbol_flags flags;        /* As per symbol */
        char oflags;                    /* Needed for deref of far str*/
        int type;                       /* type (from symbol table) */
        Type *cast_type;
        int  offset;
        int  base_offset;               /* Where the variable is located on the stack */
        unsigned char vol_read;         /* a volatile object was loaded to form this lvalue */
        unsigned char wide_lit;         /* value is a wide-string address */
        unsigned char wide_conv;        /* a pointer or array cast converted that address */
        unsigned char wide_elem;        /* lvalue is an element of that string */
} ;

/* Enable optimisations that are longer than the conventional sequence */
enum optimisation {
        OPT_LSHIFT32       = (1 << 0),
        OPT_RSHIFT32       = (1 << 1),
        OPT_ADD32          = (1 << 2),
        OPT_SUB16          = (1 << 3),
        OPT_SUB32          = (1 << 4),
        OPT_INT_COMPARE    = (1 << 5),
        OPT_LONG_COMPARE   = (1 << 6),
        OPT_UCHAR_MULT     = (1 << 7),
        OPT_DOUBLE_CONST   = (1 << 8),
        OPT_CHAR_COMPARE   = (1 << 9),
        OPT_CONST_MUL      = (1 << 10),
        OPT_SWITCH_BYTE    = (1 << 11),
};

enum maths_mode {
    MATHS_Z80,  // Classic z80 mode
    MATHS_IEEE, // 32 bit ieee
    MATHS_MBFS,  // 32 bit Microsoft single precision
    MATHS_MBF40, // 40 bit Microsoft
    MATHS_MBF64, // 64 bit Microsoft double precision
    MATHS_Z88,   // Special handling for z88 (subtype of MATHS_Z80)
    MATHS_IEEE16, // Used for _Float16
    MATHS_AM9511  // AM9511 math processor format
};



#define dump_type(type) do { \
        UT_string *output; \
        utstring_new(output); \
        type_describe(type,output); \
        printf("%s\n", utstring_body(output)); \
        utstring_free(output); \
    } while (0)


extern UT_string *debug_utstr;
extern UT_string *debug2_utstr;
extern int        scope_block;
extern int        current_block;
extern char       c_debug_entry_points;


#endif
