/*
 *  Get a free File Control Block
 *
 *  27/1/2002 - djm
 *
 *  $Id: getfcb.c $
 */


#include <cpm.h>
#include <stdio.h>




struct fcb *getfcb(void)
{
    struct fcb  *fcb;

    for ( fcb = _fcb ; fcb < &_fcb[MAXFILE]; fcb++ ) {
        if ( fcb->use == 0 ) {
            fcb->use   = U_READ;
            fcb->rwptr = 0;
			fcb->record_nr = 0;
            fcb->cached_record = 0xffffffff;
            fcb->rnr_dirty = 0;
            fcb->dirty = 0;
            return fcb;
        }
    }
    return NULL;
}
