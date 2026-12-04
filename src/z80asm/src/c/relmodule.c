//-----------------------------------------------------------------------------
// z80asm
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "die.h"
#include "relmodule.h"
#include "utlist.h"
#include "xassert.h"
#include "xmalloc.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define ADDR_ABSOLUTE           0
#define ADDR_PROG_RELATIVE      1
#define ADDR_DATA_RELATIVE      2
#define ADDR_COMMON_RELATIVE    3

//-----------------------------------------------------------------------------
// Errors / log function
//-----------------------------------------------------------------------------
#ifdef UNIT_TESTS
#define LOG(...) fprintf(stdout, __VA_ARGS__)

static void error_file_open(const char* filename) {
    fprintf(stderr, "error: cannot open '%s'\n", filename);
}

static void error_invalid_object_file(const char* filename) {
    fprintf(stderr, "error: invalid object file '%s'\n", filename);
}

#else
#include "errors.h"
#define LOG(...)
#endif
 
//-----------------------------------------------------------------------------
// Fixup
//-----------------------------------------------------------------------------
Fixup* fixup_new(FixupType type) {
    Fixup* fixup = xnew(Fixup);
    fixup->type = type;
    return fixup;
}

Fixup* fixup_new_internal(struct segment_t* location_segment, int location_offset,
    struct segment_t* target_segment, int target_offset) {
    Fixup* fixup = fixup_new(FIXUP_INTERNAL);
    fixup->location_segment = location_segment;
    fixup->location_offset = location_offset;
    fixup->internal.target_segment = target_segment;
    fixup->internal.target_offset = target_offset;
    return fixup;
}

Fixup* fixup_new_external(struct segment_t* location_segment, int location_offset,
    const char* name, int addend) {
    Fixup* fixup = fixup_new(FIXUP_EXTERNAL);
    fixup->location_segment = location_segment;
    fixup->location_offset = location_offset;
    fixup->external.name = xstrdup(name);
    fixup->external.addend = addend;
    return fixup;
}

void fixup_free(Fixup* fixup) {
    switch (fixup->type) {
    case FIXUP_INTERNAL:
        xfree(fixup->internal.name);
        break;
    case FIXUP_EXTERNAL:
        xfree(fixup->external.name);
        break;
    default:
        xassert(0);
    }
    xfree(fixup);
}

//-----------------------------------------------------------------------------
// DefSymbol
//-----------------------------------------------------------------------------
DeclSymbol* decl_symbol_new(const char* name) {
    DeclSymbol* symbol = xnew(DeclSymbol);
    symbol->name = xstrdup(name);
    return symbol;
}

void decl_symbol_free(DeclSymbol* symbol) {
    xfree(symbol->name);
    xfree(symbol);
}

DefSymbol* def_symbol_new(const char* name, struct segment_t* segment, int offset) {
    DefSymbol* symbol = xnew(DefSymbol);
    symbol->name = xstrdup(name);
    symbol->segment = segment;
    symbol->offset = offset;
    return symbol;
}

void def_symbol_free(DefSymbol* symbol) {
    xfree(symbol->name);
    xfree(symbol);
}

//-----------------------------------------------------------------------------
// Segment
//-----------------------------------------------------------------------------
Segment* segment_new(SegmentType type) {
    Segment* segment = xnew(Segment);
    segment->type = type;
    return segment;
}

void segment_free(Segment* segment) {
    xfree(segment->bytes);
    xfree(segment);
}

//-----------------------------------------------------------------------------
// chain external and external plus offset fixups
//-----------------------------------------------------------------------------
Chain* chain_new(Segment* segment, int head, int location) {
    Chain* chain = xnew(Chain);
    chain->segment = segment;
    chain->head = head;
    chain->location = location;
    return chain;
}

void chain_free(Chain* chain) {
    xfree(chain);
}

ExtChain* ext_chain_new(Segment* segment, int head, const char* name) {
    ExtChain* chain = xnew(ExtChain);
    chain->segment = segment;
    chain->head = head;
    chain->name = xstrdup(name);
    return chain;
}

void ext_chain_free(ExtChain* chain) {
    xfree(chain->name);
    xfree(chain);
}

Addend* addend_new(Segment* segment, int offset, int addend) {
    Addend* addend_obj = xnew(Addend);
    addend_obj->segment = segment;
    addend_obj->offset = offset;
    addend_obj->addend = addend;
    return addend_obj;
}

void addend_free(Addend* addend) {
    xfree(addend);
}

//-----------------------------------------------------------------------------
// Rel Module
//-----------------------------------------------------------------------------
RelModule* rel_module_new(void) {
    RelModule* rel = xnew(RelModule);
    rel->code = segment_new(SEG_CODE);
    rel->data = segment_new(SEG_DATA);
    rel->cur_segment = rel->code;
    return rel;
}

void rel_module_free(RelModule* rel) {
    xfree(rel->filename);
    xfree(rel->module_name);
    xfree(rel->bytes);
    segment_free(rel->code);
    segment_free(rel->data);
    {
        Fixup* elem, * tmp;
        DL_FOREACH_SAFE(rel->fixups, elem, tmp) {
            DL_DELETE(rel->fixups, elem);
            fixup_free(elem);
        }
    }
    {
        DefSymbol* elem, * tmp;
        DL_FOREACH_SAFE(rel->symbols, elem, tmp) {
            DL_DELETE(rel->symbols, elem);
            def_symbol_free(elem);
        }
    }
    {
        DeclSymbol* elem, * tmp;
        DL_FOREACH_SAFE(rel->decl_symbols, elem, tmp) {
            DL_DELETE(rel->decl_symbols, elem);
            decl_symbol_free(elem);
        }
    }
    {
        Chain* elem, * tmp;
        DL_FOREACH_SAFE(rel->chains, elem, tmp) {
            DL_DELETE(rel->chains, elem);
            chain_free(elem);
        }
    }
    {
        ExtChain* elem, * tmp;
        DL_FOREACH_SAFE(rel->ext_chains, elem, tmp) {
            DL_DELETE(rel->ext_chains, elem);
            ext_chain_free(elem);
        }
    }
    {
        Addend* elem, * tmp;
        DL_FOREACH_SAFE(rel->addends, elem, tmp) {
            DL_DELETE(rel->addends, elem);
            addend_free(elem);
        }
    }

    xfree(rel);
}

//-----------------------------------------------------------------------------
// Rel parser
//-----------------------------------------------------------------------------
static void rel_rewind(RelModule* rel) {
    // init cursor
    rel->cur_byte = -1;
    rel->cur_bit = 0;

    // point to code section
    rel->cur_segment = rel->code;

    // rewind location
    rel->code->location = 0;
    rel->data->location = 0;
}

static void rel_get_boundary(RelModule* rel) {
    rel->cur_bit = 0;   // force advance to next byte on next rel_get_bit()
}

static int rel_get_bit(RelModule* rel) {
    if (rel->cur_bit < 1) {
        rel->cur_byte++;
        rel->cur_bit = 0x80;
        if (rel->cur_byte >= rel->size) {
            die("reading beyond end of rel file %s\n", rel->filename);
        }
    }
    int bit = (rel->bytes[rel->cur_byte] & rel->cur_bit) == 0 ? 0 : 1;
    rel->cur_bit >>= 1;
    return bit;
}

static int rel_get_bits(RelModule* rel, int nbits) {
    int result = 0;
    for (int i = 0; i < nbits; i++) {
        result = (result << 1) | rel_get_bit(rel);
    }
    if (nbits == 16) {
        result = ((result >> 8) & 0xff) | ((result << 8) & 0xff00);
    }
    return result;
}

static void rel_get_name(RelModule* rel, char** name) {
    int size = rel_get_bits(rel, 3);
    xfree(*name);
    *name = xmalloc(size + 1);
    for (int i = 0; i < size; i++) {
        (*name)[i] = rel_get_bits(rel, 8) & 0xff;
    }
    (*name)[size] = '\0';
}

static void rel_get_addr(RelModule* rel, int* addr_type, int* addr) {
    *addr_type = rel_get_bits(rel, 2);
    *addr = rel_get_bits(rel, 16);
}

static void check_addr_type(RelModule* rel, int addr_type) {
    switch (addr_type) {
    case ADDR_ABSOLUTE:
        die("invalid address type %d in rel file %s\n", addr_type, rel->filename);
        break;
    case ADDR_PROG_RELATIVE:
        if (rel->cur_segment->type != SEG_CODE) {
            die("invalid rel file %s reference to data segment with code address\n", rel->filename);
        }
        break;
    case ADDR_DATA_RELATIVE:
        if (rel->cur_segment->type != SEG_DATA) {
            die("invalid rel file %s reference to code segment with data address\n", rel->filename);
        }
        break;
    case ADDR_COMMON_RELATIVE:
        die("common segments not supported in rel file %s\n", rel->filename);
        break;
    default:
        xassert(0);
    }
}

// parse each item in the rel file, returning true if there are more items to parse
// pass PASS_SCAN: establish sizes, load decl_symbols names
// pass PASS_PARSE: load data structures
typedef enum { PASS_SCAN, PASS_PARSE } ParsePass;

static bool rel_parse_item(RelModule* rel, ParsePass pass) {
    char* name = NULL;
    int addr_type = 0, addr = 0;

    if (rel_get_bit(rel) == 0) {
        // data byte
        uint8_t byte = rel_get_bits(rel, 8) & 0xff;
        if (pass == PASS_PARSE) {
            if (rel->cur_segment->location >= rel->cur_segment->size) {
                die("invalid rel file %s writing beyond end of data\n", rel->filename);
            }
            rel->cur_segment->bytes[rel->cur_segment->location++] = byte;
        }
    }
    else {
        int type = rel_get_bits(rel, 2);
        switch (type) {

        case 0: {
            int item = rel_get_bits(rel, 4);
            switch (item) {

            case 0:
                // entry symbol
                rel_get_name(rel, &name);
                if (pass == PASS_SCAN) {
                    DeclSymbol* symbol = decl_symbol_new(name);
                    DL_APPEND(rel->decl_symbols, symbol);
                }
                break;

            case 1:
                // select common block
                rel_get_name(rel, &name);
                die("common blocks in rel file %s not supported\n", rel->filename);
                break;

            case 2:
                // program name
                rel_get_name(rel, &name);
                if (pass == PASS_SCAN) {
                    xfree(rel->module_name);
                    rel->module_name = xstrdup(name);
                }
                break;

            case 3:
            case 4:
            case 8:
                // unused
                die("invalid rel file %s link item %d\n", rel->filename, item);
                break;

            case 5:
                // define common size
                rel_get_addr(rel, &addr_type, &addr);
                rel_get_name(rel, &name);
                check_addr_type(rel, addr_type);
                die("common blocks in rel file %s not supported\n", rel->filename);
                break;

            case 6:
                // chain external
                rel_get_addr(rel, &addr_type, &addr);
                rel_get_name(rel, &name);
                if (pass == PASS_PARSE) {
                    switch (addr_type) {
                    case ADDR_ABSOLUTE:
                        if (addr != 0) {
                            die("invalid chain external ABS 0x%04x in rel file %s\n",
                                addr, rel->filename);
                        }
                        // unused EXTERN, no chain to create
                        break;
                    case ADDR_PROG_RELATIVE: {
                        ExtChain* ext_chain = ext_chain_new(rel->code, addr, name);
                        DL_APPEND(rel->ext_chains, ext_chain);
                        break;
                    }
                    case ADDR_DATA_RELATIVE: {
                        ExtChain* ext_chain = ext_chain_new(rel->data, addr, name);
                        DL_APPEND(rel->ext_chains, ext_chain);
                        break;
                    }
                    case ADDR_COMMON_RELATIVE:
                        die("common segments not supported in rel file %s\n", rel->filename);
                        break;
                    default:
                        xassert(0);
                    }

                }
                break;

            case 7:
                // entry point
                rel_get_addr(rel, &addr_type, &addr);
                rel_get_name(rel, &name);
                if (pass == PASS_PARSE) {
                    switch (addr_type) {
                    case ADDR_ABSOLUTE:
                        die("invalid address type %d in rel file %s\n", addr_type, rel->filename);
                        break;
                    case ADDR_PROG_RELATIVE: {
                        DefSymbol* symbol = def_symbol_new(name, rel->code, addr);
                        DL_APPEND(rel->symbols, symbol);
                        break;
                    }
                    case ADDR_DATA_RELATIVE: {
                        DefSymbol* symbol = def_symbol_new(name, rel->data, addr);
                        DL_APPEND(rel->symbols, symbol);
                        break;
                    }
                    case ADDR_COMMON_RELATIVE:
                        die("common segments not supported in rel file %s\n", rel->filename);
                        break;
                    default:
                        xassert(0);
                    }
                }
                break;

            case 9:
                // external plus offset
                rel_get_addr(rel, &addr_type, &addr);
                if (pass == PASS_PARSE) {
                    Addend* addend = addend_new(rel->cur_segment, rel->cur_segment->location, addr);
                    DL_APPEND(rel->addends, addend);
                }
                break;

            case 10:
                // define data size
                rel_get_addr(rel, &addr_type, &addr);
                if (pass == PASS_SCAN) {
                    rel->data->size = addr;
                    xfree(rel->data->bytes);
                    rel->data->bytes = xcalloc(1, MAX(1, rel->data->size));
                }
                break;

            case 11:
                // set location counter
                rel_get_addr(rel, &addr_type, &addr);
                if (pass == PASS_PARSE) {
                    switch (addr_type) {
                    case ADDR_ABSOLUTE:
                        die("invalid address type %d in rel file %s\n", addr_type, rel->filename);
                        break;
                    case ADDR_PROG_RELATIVE:
                        rel->cur_segment = rel->code;
                        rel->cur_segment->location = addr;
                        break;
                    case ADDR_DATA_RELATIVE:
                        rel->cur_segment = rel->data;
                        rel->cur_segment->location = addr;
                        break;
                    case ADDR_COMMON_RELATIVE:
                        die("common segments not supported in rel file %s\n", rel->filename);
                        break;
                    default:
                        xassert(0);
                    }
                }
                break;

            case 12:
                // chain address
                // note: never saw one in the wild, test data does not cover it, so there may be bugs
                rel_get_addr(rel, &addr_type, &addr);
                check_addr_type(rel, addr_type);
                if (pass == PASS_PARSE) {
                    Chain* chain = chain_new(rel->cur_segment, addr, rel->cur_segment->location);
                    DL_APPEND(rel->chains, chain);
                }
                break;

            case 13:
                // define program size
                rel_get_addr(rel, &addr_type, &addr);
                if (pass == PASS_SCAN) {
                    rel->code->size = addr;
                    xfree(rel->code->bytes);
                    rel->code->bytes = xcalloc(1, MAX(1, rel->code->size));
                }
                break;

            case 14:
                // end module
                rel_get_addr(rel, &addr_type, &addr);
                rel_get_boundary(rel);
                // Note: addr not parsed as z80asm does not use the start symbol of the module
                break;

            case 15:
                // end file
                xfree(name);
                return false;

            default:
                xassert(0);
                break;
            }
            break;
        }

        case 1:
            // program relative
            addr = rel_get_bits(rel, 16);
            if (pass == PASS_PARSE) {
                Fixup* fixup = fixup_new_internal(rel->cur_segment, rel->cur_segment->location,
                    rel->code, addr);
                DL_APPEND(rel->fixups, fixup);
                rel->cur_segment->bytes[rel->cur_segment->location++] = 0;
                rel->cur_segment->bytes[rel->cur_segment->location++] = 0;
            }
            break;

        case 2:
            // data relative
            addr = rel_get_bits(rel, 16);
            if (pass == PASS_PARSE) {
                Fixup* fixup = fixup_new_internal(rel->cur_segment, rel->cur_segment->location,
                    rel->data, addr);
                DL_APPEND(rel->fixups, fixup);
                rel->cur_segment->bytes[rel->cur_segment->location++] = 0;
                rel->cur_segment->bytes[rel->cur_segment->location++] = 0;
            }
            break;

        case 3:
            // common relative
            addr = rel_get_bits(rel, 16);
            die("common blocks in rel file %s not supported\n", rel->filename);
            break;

        default:
            xassert(0);
            break;
        }
    }

    xfree(name);
    return true;
}

bool rel_module_load(RelModule* rel, const char* filename) {
    if (rel->state == REL_LOADED || 
        rel->state == REL_SCANNED || 
        rel->state == REL_PARSED) {
        return true;
    }

    // open file
    FILE* fp = fopen(filename, "rb");
    if (fp == NULL) {
        error_file_open(filename);
        return false;
    }

    xfree(rel->filename);
    rel->filename = xstrdup(filename);

    // read file size
    fseek(fp, 0, SEEK_END);
    rel->size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (rel->size == 0) {
        error_invalid_object_file(filename);
        fclose(fp);
        return false;
    }

    // read file data
    xfree(rel->bytes);
    rel->bytes = xcalloc(1, MAX(1, rel->size));
    size_t count = fread(rel->bytes, 1, rel->size, fp);
    if (count != rel->size) {
        error_invalid_object_file(filename);
        fclose(fp);
        return false;
    }
    fclose(fp);
    
    rel_rewind(rel);
    rel->state = REL_LOADED;

    return true;
}

static Fixup* find_internal_fixup(RelModule* rel, Segment* seg, int location) {
    Fixup* fixup;
    DL_FOREACH(rel->fixups, fixup) {
        if (fixup->type == FIXUP_INTERNAL &&
            fixup->location_segment == seg &&
            fixup->location_offset == location)
            return fixup;
    }

    return NULL;
}

static void apply_chains(RelModule* rel) {
    Chain* chain, *tmp;
    DL_FOREACH_SAFE(rel->chains, chain, tmp) {
        int ptr = chain->head;
        while (ptr != 0) {
            if (ptr + 1 >= chain->segment->size) {
                die("invalid rel file %s writing beyond end of data\n", rel->filename);
            }

            // look for the chain link in the internal fixups
            Fixup* link = find_internal_fixup(rel, chain->segment, ptr);
            int next_ptr = link ? link->internal.target_offset : 0;

            Fixup* fixup = fixup_new_internal(chain->segment, ptr,
                chain->segment, chain->location);
            DL_APPEND(rel->fixups, fixup);

            if (link) {
                DL_DELETE(rel->fixups, link);
                fixup_free(link);
            }

            ptr = next_ptr;
        }

        // chain resolved, remove it from the list
        DL_DELETE(rel->chains, chain);
        chain_free(chain);
    }
}

static void apply_ext_chains(RelModule* rel) {
    ExtChain* chain, *tmp;
    DL_FOREACH_SAFE(rel->ext_chains, chain, tmp) {
        int ptr = chain->head;
        while (ptr != 0) {
            if (ptr + 1 >= chain->segment->size) {
                die("invalid rel file %s writing beyond end of data\n", rel->filename);
            }

            // look for the chain link in the internal fixups
            Fixup* link = find_internal_fixup(rel, chain->segment, ptr);
            int next_ptr = link ? link->internal.target_offset : 0;

            Fixup* fixup = fixup_new_external(chain->segment, ptr, chain->name, 0);
            DL_APPEND(rel->fixups, fixup);

            if (link) {
                DL_DELETE(rel->fixups, link);
                fixup_free(link);
            }

            ptr = next_ptr;
        }

        // chain resolved, remove it from the list
        DL_DELETE(rel->ext_chains, chain);
        ext_chain_free(chain);
    }
}

static void apply_addends(RelModule* rel) {
    Addend* addend, *tmp;
    DL_FOREACH_SAFE(rel->addends, addend, tmp) {
        // search addend in the list of external fixups
        bool found = false;
        Fixup* fixup;
        DL_FOREACH(rel->fixups, fixup) {
            if (fixup->location_segment == addend->segment &&
                fixup->location_offset == addend->offset) {
                fixup->external.addend = addend->addend;
                found = true;
                break;
            }
        }
        if (!found) {
            die("invalid rel file %s addend at %d not found in external fixups\n", rel->filename, addend->offset);
        }

        // addend resolved, remove it from the list
        DL_DELETE(rel->addends, addend);
        addend_free(addend);
    }
}

#ifdef UNIT_TESTS
static const char* rel_state_name(RelModuleState state) {
    switch (state) {
    case REL_EMPTY: return "REL_EMPTY";
    case REL_LOADED: return "REL_LOADED";
    case REL_SCANNED: return "REL_SCANNED";
    case REL_PARSED: return "REL_PARSED";
    default: return "REL_UNKNOWN";
    }
}

static const char* rel_segment_name(const RelModule* rel, const Segment* segment) {
    if (segment == NULL) {
        return "null";
    }
    if (segment == rel->code) {
        return "code";
    }
    if (segment == rel->data) {
        return "data";
    }
    return "unknown";
}

static void rel_dump(const RelModule* rel) {
    LOG("rel_dump begin\n");
    LOG("  state=%s (%d)\n", rel_state_name(rel->state), rel->state);
    LOG("  filename=%s\n", rel->filename ? rel->filename : "(null)");
    LOG("  module_name=%s\n", rel->module_name ? rel->module_name : "(null)");
    LOG("  size=0x%04x cur_byte=0x%04x cur_bit=%d\n", rel->size, rel->cur_byte, rel->cur_bit);

    LOG("  code: size=0x%04x location=0x%04x\n",
        rel->code ? rel->code->size : -1,
        rel->code ? rel->code->location : -1);
	for (int addr = 0; addr < rel->code->size; addr++) {
		int byte = rel->code->bytes[addr];
		LOG("    0x%04x  0x%02x  '%c'\n", 
			addr, byte, byte >= 32 && byte < 127 ? byte : '.');
	}
    LOG("  data: size=0x%04x location=0x%04x\n",
        rel->data ? rel->data->size : -1,
        rel->data ? rel->data->location : -1);
	for (int addr = 0; addr < rel->data->size; addr++) {
		int byte = rel->data->bytes[addr];
		LOG("    0x%04x  0x%02x  '%c'\n", 
			addr, byte, byte >= 32 && byte < 127 ? byte : '.');
	}
    LOG("  cur_segment=%s\n", rel_segment_name(rel, rel->cur_segment));

    {
        int index = 0;
        Fixup* fixup;
        LOG("  fixups:\n");
        DL_FOREACH(rel->fixups, fixup) {
            if (fixup->type == FIXUP_INTERNAL) {
                LOG("    [%d] type=internal location=%s:0x%04x name=%s target=%s:0x%04x\n",
                    index++,
                    rel_segment_name(rel, fixup->location_segment),
                    fixup->location_offset,
                    fixup->internal.name,
                    rel_segment_name(rel, fixup->internal.target_segment),
                    fixup->internal.target_offset);
            }
            else {
                LOG("    [%d] type=external location=%s:0x%04x name=%s addend=0x%04x\n",
                    index++,
                    rel_segment_name(rel, fixup->location_segment),
                    fixup->location_offset,
                    fixup->external.name,
                    fixup->external.addend);
            }
        }
        if (index == 0) {
            LOG("    (empty)\n");
        }
    }

    {
        int index = 0;
        DefSymbol* symbol;
        LOG("  symbols:\n");
        DL_FOREACH(rel->symbols, symbol) {
            LOG("    [%d] name=%s segment=%s offset=0x%04x\n",
                index++,
                symbol->name,
                rel_segment_name(rel, symbol->segment),
                symbol->offset);
        }
        if (index == 0) {
            LOG("    (empty)\n");
        }
    }

    {
        int index = 0;
        DeclSymbol* symbol;
        LOG("  decl_symbols:\n");
        DL_FOREACH(rel->decl_symbols, symbol) {
            LOG("    [%d] name=%s\n", index++, symbol->name);
        }
        if (index == 0) {
            LOG("    (empty)\n");
        }
    }

    {
        int index = 0;
        Chain* chain;
        LOG("  chains:\n");
        DL_FOREACH(rel->chains, chain) {
            LOG("    [%d] segment=%s head=0x%04x location=0x%04x\n",
                index++,
                rel_segment_name(rel, chain->segment),
                chain->head,
                chain->location);
        }
        if (index == 0) {
            LOG("    (empty)\n");
        }
    }

    {
        int index = 0;
        ExtChain* chain;
        LOG("  ext_chains:\n");
        DL_FOREACH(rel->ext_chains, chain) {
            LOG("    [%d] segment=%s head=0x%04x name=%s\n",
                index++,
                rel_segment_name(rel, chain->segment),
                chain->head,
                chain->name);
        }
        if (index == 0) {
            LOG("    (empty)\n");
        }
    }

    {
        int index = 0;
        Addend* addend;
        LOG("  addends:\n");
        DL_FOREACH(rel->addends, addend) {
            LOG("    [%d] segment=%s offset=0x%04x addend=%d\n",
                index++,
                rel_segment_name(rel, addend->segment),
                addend->offset,
                addend->addend);
        }
        if (index == 0) {
            LOG("    (empty)\n");
        }
    }

    LOG("rel_dump end\n");
}
#endif

void rel_module_scan(RelModule* rel) {
    if (rel->state == REL_SCANNED || 
        rel->state == REL_PARSED) {
        return;
    }

    rel_rewind(rel);
    while (rel_parse_item(rel, PASS_SCAN)) {
        // process all items
    }

    rel->state = REL_SCANNED;

#ifdef UNIT_TESTS
    rel_dump(rel);
#endif
}

void rel_module_parse(RelModule* rel) {
    if (rel->state == REL_PARSED) {
        return;
    }

    ParsePass start_pass = (rel->state == REL_SCANNED) ? PASS_PARSE : PASS_SCAN;
    for (ParsePass pass = start_pass; pass <= PASS_PARSE; pass++) {
        rel_rewind(rel);
        while (rel_parse_item(rel, pass)) {
            // process all items
        }
    }

    apply_chains(rel);
    apply_ext_chains(rel);
    apply_addends(rel);
    rel->state = REL_PARSED;

#ifdef UNIT_TESTS
    rel_dump(rel);
#endif
}

#ifdef UNIT_TESTS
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
#endif
