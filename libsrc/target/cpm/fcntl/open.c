/*
 *      Part of the library for fcntlt
 *
 *      int open(char *name,int access, mode_t mode)
 *
 *      djm 27/4/99
 *
 *      Flags are either:
 *
 *      O_RDONLY = 0
 *      O_WRONLY = 1   
 *      O_RDWR   = 2    
 *
 *      | with:
 *      O_APPEND = 256
 *      O_TRUNC = 512
 *
 * -----
 * $Id: open.c $
 */

#include <cpm.h>
#include <stdio.h>
#include <fcntl.h>      /* Or is it unistd.h, who knows! */

int open(char *name, int flags, mode_t mode)
{
    struct fcb *fc;
    unsigned char uid,pad;
    int   fd;
    int   isdev;
    int   existed = 0;

    if ( ( fc = getfcb() ) == NULL ) {
        return -1;
    }

    isdev = setfcb(fc,name) != 0;
    if ( !isdev ) {  /* We had a real file, not a device */
        if ( (flags & 3) == O_RDONLY && bdos(CPM_VERS,0) >= 0x30 )
            fc->name[5] |= 0x80;    /* F6' */

        uid = swapuid(fc->uid);

        if (flags & O_TRUNC)
            existed = (remove(name) == 0);

        if ( bdos(CPM_OPN,fc) == -1 ) {
            clearfcb(fc);
            if ( (flags & O_CREAT) || existed ) { /* If returned error and writer then create */
                fd = creat(name,0);
                swapuid(uid);
                if ( fd == -1 )
                    return -1;
                fc = (struct fcb *)fd;
            } else {
                swapuid(uid);
                return -1;   /* An error */
            }
        } else {
            swapuid(uid);
        }
        fc->use = (flags + 1 ) & 0xff;
    } else {
        fc->uid = getuid();
    }

    /* we keep an extra byte in the FCB struct to support random access,
       but at the moment we use only a "TEXT/BINARY" discrimination flag */

    fc->mode = mode & _IOTEXT;

    if ( !isdev && (flags & O_APPEND) ) {
        fc->use=U_RDWR;
        lseek((int)fc,0L,SEEK_END);
    }
    return (int)fc;
}
