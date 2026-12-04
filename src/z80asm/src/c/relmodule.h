//-----------------------------------------------------------------------------
// z80asm
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include <stdbool.h>
#include <stdint.h>

// section names
#define CSEG_SECTION_NAME	"cseg"
#define DSEG_SECTION_NAME	"dseg"
#define INTERNAL_FIXUP_SYM_PREFIX   "INTERNAL_FIXUP"

struct segment_t;

// type of fixup
typedef enum {
    FIXUP_INTERNAL,
    FIXUP_EXTERNAL
} FixupType;

// one fixup in a rel module
typedef struct fixup_t {
    FixupType type;

    // where to apply the fixup
    struct segment_t* location_segment;
    int location_offset;

    // what to write there
    union {
        // FIXUP_INTERNAL
        struct {
            char* name;     // defined by the linker
            struct segment_t* target_segment;
            int target_offset;
        } internal;

        // FIXUP_EXTERNAL
        struct {
            char* name;
            int addend;
        } external;
    };

    struct fixup_t* next, * prev;
} Fixup;

Fixup* fixup_new(FixupType type);
Fixup* fixup_new_internal(struct segment_t* location_segment, int location_offset,
    struct segment_t* target_segment, int target_offset);
Fixup* fixup_new_external(struct segment_t* location_segment, int location_offset,
    const char* name, int addend);
void fixup_free(Fixup* fixup);


// list of public symbols declared in a rel module
typedef struct decl_symbol_t {
    char* name;             // name of symbol
    struct decl_symbol_t* next, * prev; // linked list
} DeclSymbol;

DeclSymbol* decl_symbol_new(const char* name);
void decl_symbol_free(DeclSymbol* symbols);


// list of defined symbols
typedef struct def_symbol_t {
    char* name;                 // defined symbol name
    struct segment_t* segment;  // segment where symbol is defined
    int offset;                 // offset into segment of symbol value
    struct def_symbol_t* next, * prev; // linked list
} DefSymbol;

DefSymbol* def_symbol_new(const char* name, struct segment_t* segment, int offset);
void def_symbol_free(DefSymbol* symbol);


// one segment of a rel module (code or data)
typedef enum {
    SEG_CODE,
    SEG_DATA
} SegmentType;

typedef struct segment_t {
    SegmentType type;       // segment type (code or data)
    uint8_t* bytes;         // data bytes
    int size;               // size
    int location;           // current location
} Segment;

Segment* segment_new(SegmentType type);
void segment_free(Segment* segment);


// list of internal chain records to apply at the end of the rel module
typedef struct chain_t {
    Segment* segment;       // segment where the chain lives
    int head;               // offset into segment of first chain record
    int location;           // location into segment to write the fixup
    struct chain_t* next, * prev;   // linked list
} Chain;

Chain* chain_new(Segment* segment, int head, int location);
void chain_free(Chain* chain);


// list of chain external records to apply at the end of the rel module
typedef struct ext_chain_t {
    Segment* segment;       // segment where the chain lives
    int head;               // offset into segment of first chain record
    char* name;             // name of external symbol to apply to the chain
    struct ext_chain_t* next, * prev;   // linked list
} ExtChain;

ExtChain* ext_chain_new(Segment* segment, int head, const char* name);
void ext_chain_free(ExtChain* chain);


// list of addend symbols to apply at the end of the rel module
typedef struct addend_t {
    Segment* segment;       // segment where the addend lives
    int offset;             // offset into segment of addend
    int addend;             // addend value
    struct addend_t* next, * prev;   // linked list
} Addend;

Addend* addend_new(Segment* segment, int offset, int addend);
void addend_free(Addend* addend);


typedef enum {
    REL_EMPTY,
    REL_LOADED,
    REL_SCANNED,
    REL_PARSED
} RelModuleState;

// one rel module read from a file
typedef struct rel_module_t {
    RelModuleState state;   // current state of the rel module

    char* filename;         // file name for error messages
    char* module_name;      // module name

    uint8_t* bytes;         // data read from file
    int size;               // size of the data from file
    int cur_byte;           // point to current byte
    int cur_bit;            // bit mask of next bit

    Segment* code;          // code segment
    Segment* data;          // data segment
    Segment* cur_segment;   // point to current segment

    Fixup* fixups;          // list of fixups in the module
    DefSymbol* symbols;       // list of defined symbols in the module
    DeclSymbol* decl_symbols; // list of symbols declared in the module

    Chain* chains;          // list of chain internal records to apply at the end
    ExtChain* ext_chains;   // list of chain external records to apply at the end
    Addend* addends;        // list of addend symbols to apply at the end

} RelModule;

// create and free a rel module
RelModule* rel_module_new(void);
void rel_module_free(RelModule* rel);

// load the rel file into memory
bool rel_module_load(RelModule* rel, const char* filename);

// scan the REL file, populate only decl_symbols names
void rel_module_scan(RelModule* rel);

// parse the REL file, populate all data structures
void rel_module_parse(RelModule* rel);
