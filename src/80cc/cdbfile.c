#include "ccdefs.h"


static void write_cdb_type(UT_string *output, Type *type,int comma);

// Set while an E: record is written: an enum object's type is SE<F<file>$<tag>>
static int write_enum_tags = 0;


static void encode_cdbstring(UT_string *dest, const char *toencode)
{
    char c;

    while ( ( c = *toencode++) != 0 ) {
        if ( isalpha(c)) {
            utstring_printf(dest, "%c", c);
        } else {
            utstring_printf(dest, "_%02x",c);
        }
    }
}


/* Emit one cdb record into the defc stream as an encoded __CDBINFO__ symbol.
 * The linker map carries these through to the debugger, which decodes them
 * back into the .cdb (see ticks/syms.c). */
static void emit_cdb_defc(const char *record)
{
    utstring_printf(debug2_utstr, "; %s\n", record);
    utstring_printf(debug2_utstr,"\tPUBLIC\t__CDBINFO__");
    encode_cdbstring(debug2_utstr, record);
    utstring_printf(debug2_utstr,"\n");
    utstring_printf(debug2_utstr,"\tdefc\t__CDBINFO__");
    encode_cdbstring(debug2_utstr, record);
    utstring_printf(debug2_utstr," = 1\n");
}


void debug_write_module(void)
{
    UT_string *temp;

    utstring_new(temp);
    utstring_printf(temp,"M:%.*s",(int)strlen(Filename)-2,Filename+1);
    emit_cdb_defc(utstring_body(temp));
    utstring_free(temp);
}


/* C = code, E = data, B = stack */

// An array sized by its initialiser: its record waits until initials() has sized it
int debug_size_pending(Type *type)
{
    return type->kind == KIND_ARRAY && type->size == -1;
}

// Whether an object is an enum, or an array of or a pointer to one
static int has_enum_tag(Type *type)
{
    while ( type->ptr )
        type = type->ptr;
    return type->kind == KIND_INT && type->enum_tag != NULL;
}

// Write the cdb declaration: an S: record, or for enum_record the E: record that follows it
static void write_symbol_record(SYMBOL *sym, int enum_record)
{
    UT_string *temp;
    const char *letter = enum_record ? "E" : "S";

    utstring_new(temp);

    if ( sym->storage == LSTATIC ) {
        if ( sym->ctype->kind != KIND_FUNC ) {
            utstring_printf(temp,"%s:F%.*s$%s$%d_0$",letter,(int)strlen(Filename)-2,Filename+1,sym->name,sym->level);
        } else {
            utstring_printf(temp,"F:F%.*s$%s$%d_0$",(int)strlen(Filename)-2,Filename+1,sym->name,sym->level);
        }
        utstring_printf(temp,"%d", sym->scope_block); // Scope block
        utstring_printf(temp,"(");
        utstring_printf(temp,"{%d}", sym->ctype->size);
        write_enum_tags = enum_record;
        write_cdb_type(temp, sym->ctype, 0);
        write_enum_tags = 0;
        utstring_printf(temp,")");
        if ( sym->ctype->kind != KIND_FUNC ) {
            utstring_printf(temp,",E,0,0");
        } else {
            utstring_printf(temp,",C,0,%d",sym->ctype->funcattrs.params_offset);
        }
    } else if ( sym->storage == STATIK ) {
        if ( sym->ctype->kind != KIND_FUNC ) {
            utstring_printf(temp,"%s:G$%s$%d_0$",letter,sym->name, sym->level);
        } else {
            utstring_printf(temp,"F:G$%s$%d_0$",sym->name, sym->level);
        }
        utstring_printf(temp,"%d", sym->scope_block); // Scope block
        utstring_printf(temp,"(");
        utstring_printf(temp,"{%d}", sym->ctype->size);
        write_enum_tags = enum_record;
        write_cdb_type(temp, sym->ctype, 0);
        write_enum_tags = 0;
        utstring_printf(temp,")");
        if ( sym->ctype->kind != KIND_FUNC ) {
            utstring_printf(temp,",E,0,0");
        } else {
            utstring_printf(temp,",C,0,%d,0,0,0",sym->ctype->funcattrs.params_offset);
        }
    } else if ( sym->storage == STKLOC ) {
        /* Stack local/param location is deferred to post-lowering
           (debug_write_local_at), where the ,B,1,d offset reflects the
           backend's real slot placement rather than the front-end nominal
           sym->offset.i. */
        utstring_free(temp);
        return;
    } else {
        utstring_free(temp);
        return;
    }

    // Encode the cdbstring and output it as a defc
    emit_cdb_defc(utstring_body(temp));

    utstring_free(temp);
}

void debug_write_symbol(SYMBOL *sym)
{
    // An enumerator: its value is in its enum's N: record
    if ( sym->ctype->kind == KIND_ENUM )
        return;
    write_symbol_record(sym, 0);
    if ( sym->ctype->kind != KIND_FUNC && sym->storage != STKLOC && has_enum_tag(sym->ctype) )
        write_symbol_record(sym, 1);
}

static void write_local_record(const char *fn_name, SYMBOL *sym, int offset, int enum_record)
{
    UT_string *temp;

    utstring_new(temp);
    utstring_printf(temp,"%s:L%.*s.%s$%s$%d_0$",enum_record ? "E" : "S",(int)strlen(Filename)-2,Filename+1,fn_name,sym->name,sym->level);
    utstring_printf(temp,"%d", sym->scope_block); // Scope block
    utstring_printf(temp,"(");
    utstring_printf(temp,"{%d}", sym->ctype->size);
    write_enum_tags = enum_record;
    write_cdb_type(temp, sym->ctype, 0);
    write_enum_tags = 0;
    utstring_printf(temp,")");
    utstring_printf(temp,",B,1,%d",offset);

    emit_cdb_defc(utstring_body(temp));
    utstring_free(temp);
}

/* Post-lowering emission of a stack local/param, with the frame-base-relative
   offset supplied by the caller (the IR lowerer, which knows the real slot). */
void debug_write_local_at(const char *fn_name, SYMBOL *sym, int offset)
{
    if ( sym->storage != STKLOC )
        return;

    write_local_record(fn_name, sym, offset, 0);
    if ( has_enum_tag(sym->ctype) )
        write_local_record(fn_name, sym, offset, 1);
}

// An enum's key in the debug records, F<file>$<tag>: tags are only unique within a file,
// and the file is the one the enum is first seen in (a header, if it is defined there)
char *debug_enum_key(const char *tag)
{
    UT_string *key;
    char *ret;

    utstring_new(key);
    utstring_printf(key,"F%.*s$%s",(int)strlen(Filename)-2,Filename+1,tag);
    ret = STRDUP(utstring_body(key));
    utstring_free(key);
    return ret;
}

// Write an enum's key, storage and enumerators: N:F<file>$<tag>({size}base)[(name$value)...]
void debug_write_enum(Type *type)
{
    int i;
    UT_string *temp;

    utstring_new(temp);
    utstring_printf(temp,"N:%s({%d}",type->enum_tag,type->size);
    write_cdb_type(temp, type, 0);
    utstring_printf(temp,")[");
    for ( i = 0; i < array_len(type->fields); i++) {
        Type *f = array_get_byindex(type->fields, i);
        utstring_printf(temp,"(%s$%d)",f->name,(int)f->value);
    }
    utstring_printf(temp,"]");

    emit_cdb_defc(utstring_body(temp));
    utstring_free(temp);
}

void debug_write_type(Type *type)
{
    int i;
    UT_string *temp;


    utstring_new(temp);

    if ( type->kind == KIND_STRUCT) {
        utstring_printf(temp,"T:F%.*s$%s",(int)strlen(Filename)-2,Filename+1,type->debug_tag ? type->debug_tag : type->name);
        utstring_printf(temp,"[");
        for ( i = 0; i < array_len(type->fields); i++) {
            Type *f = array_get_byindex(type->fields, i);
            if ( f->bit_size ) {
                // A bitfield as sdcc writes it: the byte holding its first bit,
                // its size in bytes, then SB<start bit>$<width>
                int offset = (int)f->offset + f->bit_offset / 8;
                int start = f->bit_offset % 8;
                utstring_printf(temp,"({%d}S:S$%s$0_0$0({%d}SB%d$%d:%s),Z,0,0)",offset,f->name,(f->bit_size + 7) / 8,start,f->bit_size,f->isunsigned ? "U" : "S");
                continue;
            }
            utstring_printf(temp,"({%d}S:S$%s$0_0$0({%d}",(int)f->offset,f->name,f->size);
            write_cdb_type(temp, f,0);
            utstring_printf(temp,"),Z,0,0)");
        }
        utstring_printf(temp,"]");
    }

    if ( utstring_len(temp) > 0 ) {
        // Encode the cdbstring and output it as a defc
        emit_cdb_defc(utstring_body(temp));
    }
    utstring_free(temp);
}

void write_cdb_type(UT_string *output, Type *type,int comma)
{
    if ( type->ptr ) {
        if ( type->kind == KIND_ARRAY ) {
            utstring_printf(output,"%sDA%dx", comma ? "," : "",type->len);
        } else {
            utstring_printf(output,"%sDG", comma ? "," : "");
        }
        write_cdb_type(output, type->ptr, 1);
        return;
    }

    switch ( type->kind ) {
    case KIND_NONE:
        return;
    case KIND_VOID:
        utstring_printf(output,"%sDV",comma ? "," : "");
        break;
    case KIND_CHAR:
        utstring_printf(output,"%sSC:%s", comma ? "," : "", type->isunsigned ? "U" : "S");
        break;
    case KIND_SHORT:
        utstring_printf(output,"%sSI:%s", comma ? "," : "", type->isunsigned ? "U" : "S");
        break;
    case KIND_ACCUM16:  // Best effort
        utstring_printf(output,"%sSI:%s", comma ? "," : "", "S"); 
        break;
    case KIND_INT:
        if ( write_enum_tags && type->enum_tag ) {
            utstring_printf(output,"%sSE%s:%s", comma ? "," : "", type->enum_tag, type->isunsigned ? "U" : "S");
            break;
        }
        utstring_printf(output,"%sSI:%s", comma ? "," : "", type->isunsigned ? "U" : "S");
        break;
    case KIND_ACCUM32: // Best effort
        utstring_printf(output,"%sSL:%s", comma ? "," : "",  "S");
        break;
    case KIND_LONG:
        utstring_printf(output,"%sSL:%s", comma ? "," : "", type->isunsigned ? "U" : "S");
        break;
    case KIND_LONGLONG:
        // This is wrong, but so is sdcc
        utstring_printf(output,"%sSI:%s", comma ? "," : "", type->isunsigned ? "U" : "S");
        break;
    case KIND_FLOAT:
    case KIND_DOUBLE:    
        utstring_printf(output,"%sSF:%s", comma ? "," : "", type->isunsigned ? "U" : "S");
        break;
    case KIND_FLOAT16:
        utstring_printf(output,"%sS6:%s", comma ? "," : "", type->isunsigned ? "U" : "S");
        break;
    case KIND_ARRAY:
        utstring_printf(output,"%sDA%d", comma ? "," : "", type->size);
        break;
    case KIND_PTR:
        break;
    case KIND_CPTR:
       // utstring_printf(output,"*__far ");
        break;
    case KIND_STRUCT:
        utstring_printf(output,"%sST%s:S", comma ? "," : "", type->tag ? (type->tag->debug_tag ? type->tag->debug_tag : type->tag->name) : type->name);
        break;
    case KIND_FUNC:
        utstring_printf(output,"%sDF", comma ? "," : "");
        write_cdb_type(output,type->return_type, 1);
        return;
    case KIND_ELLIPSES:
        return;
    case KIND_PORT8:
    case KIND_PORT16:
    case KIND_ENUM:
    case KIND_CARRY:
        break;
    }
    return;

}



/*
    char tail[100];
    int  i;

    tail[0] = 0;

    if ( type->ptr )
        type_describe(type->ptr,output);

    if ( type->namespace ) {
        utstring_printf(output,"%s ", type->namespace);
    }

    if ( type->isconst ) {
        utstring_printf(output,"const ");
    }
   
    switch ( type->kind ) {
    case KIND_NONE:
        return;
    case KIND_VOID:
        utstring_printf(output, "void ");
        break;
    case KIND_CHAR:
        utstring_printf(output,"%schar ",type->isunsigned ? "unsigned " : "");
        break;
    case KIND_SHORT:
        utstring_printf(output,"%sshort ",type->isunsigned ? "unsigned " : "");
        break;
    case KIND_INT:
        utstring_printf(output,"%sint ",type->isunsigned ? "unsigned " : "");
        break;
    case KIND_LONG:
        utstring_printf(output,"%slong ",type->isunsigned ? "unsigned " : "");
        break;
    case KIND_FLOAT:
    case KIND_DOUBLE:    
        utstring_printf(output,"double ");
        break;
    case KIND_FLOAT16:
        utstring_printf(output,"_Float16 ");
        break;
    case KIND_ARRAY:
        snprintf(tail, sizeof(tail),"[%d]",type->len);
        break;
    case KIND_PTR:
        utstring_printf(output,"*");
        break;
    case KIND_CPTR:
        utstring_printf(output,"*__far ");
        break;
    case KIND_STRUCT:
        utstring_printf(output,"%s %s ",type->tag->isstruct ? "struct" : "union", type->tag->name);
        break;
    case KIND_FUNC:
        type_describe(type->return_type, output);
        utstring_printf(output,"%s(",type->name);
        for ( i = 0; i < array_len(type->parameters) ; i++ ) {
            if ( i ) utstring_printf(output,", ");
            type_describe(array_get_byindex(type->parameters,i), output);
        }
        utstring_printf(output,")");
        return;
    case KIND_ELLIPSES:
        utstring_printf(output,"...");
        return;
    case KIND_PORT8:
    case KIND_PORT16:
    case KIND_ENUM:
    case KIND_CARRY:
        break;
    }
    utstring_printf(output,"%s%s",type->name,tail);
    return;

*/
