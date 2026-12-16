/*
 *        BIN to ABC .BAS file
 *        Stefano Bodrato 5/2000
 *        WAV conversion taken from ABCcas - by Robert Juhasz, 2008
 *        New 2026 version, based on a perl script by Staffan Vilcans, avoiding the DATA instructions !
 *
 *        $Id: abc80.c $
 */

#include "appmake.h"

static char             *binname      = NULL;
static char             *crtfile      = NULL;
static char             *outfile      = NULL;
static char              audio        = 0;
static char              fast         = 0;
static char              khz_22       = 0;
static char              dumb         = 0;
static char              loud         = 0;
static int               origin       = -1;
static char              help         = 0;

/* Options that are available for this module */
option_t abc80_options[] = {
    { 'h', "help",     "Display this help",          OPT_BOOL,  &help},
    { 'b', "binfile",  "Linked binary file",         OPT_STR,   &binname },
    { 'c', "crt0file", "crt0 file used in linking",  OPT_STR,   &crtfile },
    { 'o', "output",   "Name of output file",        OPT_STR,   &outfile },
    {  0,  "audio",    "Create also a WAV file",     OPT_BOOL,  &audio },
    {  0,  "fast",     "Tweak the audio tones to run a bit faster",  OPT_BOOL,  &fast },
    {  0,  "22",       "22050hz bitrate option",     OPT_BOOL,  &khz_22 },
    {  0,  "dumb",     "Just convert to WAV a tape file",  OPT_BOOL,  &dumb },
    {  0,  "loud",     "Louder audio volume",        OPT_BOOL,  &loud },
    {  0 , "org",      "Origin of the binary",       OPT_INT,   &origin },
    {  0,  NULL,       NULL,                         OPT_NONE,  NULL }
};


unsigned char buffer[256];
char name[9]="Z88DK   ";
char ext[3]="BAC";
static int outbit, ofs;

void bitout(unsigned char b, FILE* f)
{
    int i, period;

    if (fast)
        period = 28;
    else
        period = 29;

    for (i = 0; i < period; i++)
        fputc(b, f);
}

void byteout(unsigned char b, FILE* f)
{
    int i, t = 1;

    for (i = 0; i < 8; i++) {
        if (outbit)
            outbit = 0;
        else
            outbit = 150; /* flip output bit */
        
        bitout(outbit + ofs, f);

        if (t & b) {
            /* send "1" */
            if (outbit)
                outbit = 0;
            else
                outbit = 150; /* flip output bit again if "1" */
        }

        bitout(outbit + ofs, f);

        t *= 2; /* next bit */
    }
}

void blockout(FILE* f)
{
    int i, csum;

    for (i = 0; i < 32; i++)
        byteout(0, f); /* 32 0 bytes (leading tone for block) */
    for (i = 0; i < 3; i++)
        byteout(0x16, f); /* 3 sync bytes 16H */

    byteout(0x2, f); /* STX */
    for (i = 0; i < 256; i++)  byteout(buffer[i], f); /* output the buffer */
    byteout(0x3, f); /* ETX */

    csum = 0;
    for (i = 0; i < 256; i++)
        csum += buffer[i]; /* calculate the checksum */
    csum += 3; /* csum includes ETX char!!! (as correctly stated in Mikrodatorns ABC) */
    byteout(csum & 0xff, f);
    byteout((csum >> 8) & 0xff, f);
}

void nameblockout(FILE* f)
{
    int i;

    for (i = 0; i < 3; i++)
        buffer[i] = 0xff; /* Header */
    for (i = 3; i < 11; i++)
        buffer[i] = name[i - 3]; /* Name */
    for (i = 11; i < 14; i++)
        buffer[i] = ext[i - 11]; /* Ext */
    for (i = 14; i < 256; i++)
        buffer[i] = 0; /* zeroes */
    blockout(f);
}

void datablockout(FILE* fin, FILE* fout)
{
    int blcnt;
    blcnt = 0;
    while (!feof(fin)) {
        buffer[0] = 0;
        buffer[1] = blcnt & 0xff;
        buffer[2] = (blcnt >> 8) & 0xff;
        // An incomplete read will probably happen, it is not an error condition !
        //if (1 != fread(&buffer[3], 253, 1, fin)) { fclose(fin); exit_log(1, "Routine <datablockout> could not read required data from input file\n");  };
        (void) !fread(&buffer[3], 253, 1, fin); // (void) ! to suppress warn unused result
        blockout(fout);
        blcnt++;
    }
}



void writeword(unsigned int, FILE*);


static void put16(unsigned char *p, unsigned int value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
}

/* A BAC block has 252 content bytes and a four-byte block marker.
 * The first block has one less byte available because of the 0x82 marker.
 * The padding marker is 0x00 for intermediate blocks, 0x01 for the last.
 */
static void bacpad(FILE *f, int *left, int final)
{
    int i;
    fputc(final ? 1 : 0, f);
    for (i = 0; i < *left; ++i) fputc(0, f);
    *left = 252;
}

/* Line layout: length (1), line number LE (2), token bytes, CR (1).
 * As in the Perl reference, the length includes all four overhead bytes.
 */
static void bacstmt(FILE *f, unsigned int *line, int *left,
                    const unsigned char *data, size_t n)
{
    size_t l = n + 4;
    if (l > 255) exit_log(1, "BAC line too long\n");
    if (l > (size_t)*left) bacpad(f, left, 0);
    if (l > (size_t)*left) exit_log(1, "BAC line exceeds block\n");
    ++*line;
    if (*line > 65535U) exit_log(1, "Too many BAC lines\n");
    fputc((int)l, f);
    fputc((int)(*line & 255), f);
    fputc((int)(*line >> 8), f);
    if (n && fwrite(data, 1, n, f) != n)
        exit_log(1, "Error writing BAC line\n");
    fputc(13, f);
    *left -= (int)l;
}

/* Byte-for-byte fixed-address loader from the Perl reference.
 * The two-byte fields are BOFA offset, destination and entry point.
 */
// Locate BOFA
static const unsigned char loader0[] = { 0x2a, 0x1c, 0xfe, 0x01 };    //              LD HL,($FE1C)       ; HL = BOFA
                                                                      //              LD BC,DATA_OFFSET   ; Offset from BOFA to first data line
// Locate first data line
static const unsigned char loader1[] = { 0x09, 0x11 };                //              ADD HL,BC           ; HL = first data line
                                                                      //              LD DE,LOAD_ADDR     ; Destination address (ORG)
// Initialize loader
static const unsigned char loader2[] = { 0x06, 0x00, 0x3e, 0xf8, 0x86, 0xd2 };    //  LD B,$00           ; BC high byte = 0
                                                                      //              LD A,$F8           ; Negative offset to string length
                                                                      // NEXT_LINE:   ADD A,(HL)          ; A = F8 + BASIC line length
                                                                      //              JP NC,ENTRY_POINT   ; Exit when end marker is reached
// Copy binary data
static const unsigned char loader3[] = {
    0x0e, 0x06, 0x09, 0x4f, 0xed, 0xb0, 0x23, 0x23, 0x18, 0xf0 };     //              LD C,$06           ; BC = 0006h
                                                                      //              ADD HL,BC           ; HL points to string length
                                                                      //              LD C,(HL)          ; BC = string data length
                                                                      //              LDIR                ; Copy BC bytes from HL to DE
                                                                      //              INC HL
                                                                      //              INC HL             ; Advance to next BASIC line
                                                                      //              JR NEXT_LINE


static void makebac(FILE *fin, FILE *fout, unsigned int addr, size_t len)
{
    static const unsigned char prefix_a[] = {                             // Z% = CALL(
        0x83, 0xc1, 0xf1, 0x5a, 0x00, 0xbb, 0xc7, 0x1e, 0xfe,             //        PEEK(65054%)
        0xce, 0x36, 0xc7, 0x1f, 0xfe, 0xce, 0x36, 0xce, 0x34,             //        + SWAP%(PEEK(65055%))
        0xf5, 0xc7                                                        //        - LOADER_OFFSET
    };                                                                    //      )
    static const unsigned char prefix_b[] = { 0xf8, 0xce, 0x3a, 0xb7 };
    static const unsigned char endstmt[] = { 0x86, 0x8a };                // END
    unsigned char prefix[sizeof(prefix_a) + 2 + sizeof(prefix_b)];
    unsigned char loader[sizeof(loader0) + sizeof(loader1) +
                         sizeof(loader2) + sizeof(loader3) + 6];
    unsigned char stmt[255];
    unsigned int line = 0;
    size_t pos = 0, n, p = 0;
    size_t loaderlen = sizeof(loader);
    unsigned int loader_offset = (unsigned int)(loaderlen + 2);
    int left = 251;

    if (addr > 65535U || len > 65536U - addr)
        exit_log(1, "Binary does not fit at the requested 16-bit origin\n");

    memcpy(prefix, prefix_a, sizeof(prefix_a));
    put16(prefix + sizeof(prefix_a), loader_offset);
    memcpy(prefix + sizeof(prefix_a) + 2, prefix_b, sizeof(prefix_b));

    /* 0x82 is the start marker and is not stored in BASIC RAM. */
    fputc(0x82, fout);
    bacstmt(fout, &line, &left, prefix, sizeof(prefix));

    memcpy(loader + p, loader0, sizeof(loader0)); p += sizeof(loader0);
    put16(loader + p, (unsigned int)(sizeof(prefix) + 4)); p += 2;
    memcpy(loader + p, loader1, sizeof(loader1)); p += sizeof(loader1);
    put16(loader + p, addr); p += 2;
    memcpy(loader + p, loader2, sizeof(loader2)); p += sizeof(loader2);
    //put16(loader + p, 0x00c9);  p += 2; /* Perl default: BASIC END. */
	put16(loader + p, addr);  p += 2;  /* Entry point for our program */
    memcpy(loader + p, loader3, sizeof(loader3)); p += sizeof(loader3);
    if (p != loaderlen) exit_log(1, "Internal loader size mismatch\n");

    while (pos < len) {
        if (left <= 8) bacpad(fout, &left, 0);
        n = len - pos;
        if (n > (size_t)(left - 8)) n = (size_t)(left - 8);
        if (n > 247) n = 247; /* String length is a single byte. */
        stmt[0] = 0xcb;
        stmt[1] = '"';
        stmt[2] = (unsigned char)n;
        if (fread(stmt + 3, 1, n, fin) != n)
            exit_log(1, "Error reading input binary\n");
        stmt[3 + n] = 0xbb;
        bacstmt(fout, &line, &left, stmt, n + 4);
        pos += n;
    }

    bacstmt(fout, &line, &left, endstmt, sizeof(endstmt));
    stmt[0] = 0xcb;
    stmt[1] = '"';
    stmt[2] = (unsigned char)loaderlen;
    memcpy(stmt + 3, loader, loaderlen);
    stmt[3 + loaderlen] = 0xbb;
    bacstmt(fout, &line, &left, stmt, loaderlen + 4);
    bacpad(fout, &left, 1);
}


int abc80_exec(char* target)
{
    char filename[FILENAME_MAX + 1];
    char wavfile[FILENAME_MAX + 1];
    FILE *fpin, *fpout;
    int i;
    int len;
    int blocks;
    int pos;
    int numbyte;

    if (help || binname == NULL || (crtfile == NULL && origin == -1))
        return -1;

    if (origin != -1) {
        pos = origin;
    } else {
        if ((pos = get_org_addr(crtfile)) == -1) {
            exit_log(1,"Could not find parameter ZORG (not z88dk compiled?)\n");
        }
    }

    if (loud)
        ofs = 70;
    else
        ofs = 40;

    outbit = 150;

    if (dumb) {
        strcpy(filename, binname);
    } else {

            if (outfile == NULL) {
                strcpy(filename, binname);
                suffix_change(filename, ".bac");
            } else {
                strcpy(filename, outfile);
            }
        
            if ((fpin = fopen_bin(binname, crtfile)) == NULL) {
                exit_log(1,"Can't open input file %s\n", binname);
            }


           /*
            *        Now we try to determine the size of the file
            *        to be converted
            */
            if (fseek(fpin, 0, SEEK_END)) {
                fclose(fpin);
                exit_log(1,"Couldn't determine size of file\n");
            }

            len = ftell(fpin);
        
            fseek(fpin, 0L, SEEK_SET);
        
            if ((fpout = fopen(filename, "wb")) == NULL) {
                exit_log(1, "Can't create output file %s\n", filename);
            }

            makebac(fpin, fpout, (unsigned int)pos, (size_t)len);
            fclose(fpin);
            fclose(fpout);
    }

    /* ***************************************** */
    /*  Now, if requested, create the audio file */
    /* ***************************************** */
    if ((audio) || (loud)) {
        if ((fpin = fopen(filename, "rb")) == NULL) {
            exit_log(1,"Can't open file %s for wave conversion\n", filename);
        }

        if (fseek(fpin, 0, SEEK_END)) {
            fclose(fpin);
            exit_log(1,"Couldn't determine size of file for wave conversion\n");
        }
        len = ftell(fpin);
        fseek(fpin, 0, SEEK_SET);

        strcpy(wavfile, filename);

        suffix_change(wavfile, ".RAW");

        if ((fpout = fopen(wavfile, "wb")) == NULL) {
            exit_log(1,"Can't open output waw audio file %s\n", wavfile);
        }

        blocks = len / 253;
        if (len % 253)  /* if not exact add block */
            blocks++;
        blocks++;       /* add one for name block */

        numbyte = (7 + 32 + 256) * blocks; /* 256+32+7 bytes per block */

        if (dumb)
            printf("Size:%d Blk:%d Byte:%d\n", len, blocks, numbyte);

        if (dumb)
            printf("\nAssigning name : ");

        memset(name, ' ', 8);
        name[8] = '\0';
        for (i = 0; (i < 8) && (isalnum(filename[i])); i++) {
            if (dumb)
                printf("%c", toupper(filename[i]));
            name[i] = toupper(filename[i]);
        }
        if (dumb)
            printf("\n\n");

        nameblockout(fpout);
        datablockout(fpin, fpout);

        fclose(fpin);
        fclose(fpout);

        /* Now complete with the WAV header */
        if (khz_22)
            raw2wav_22k(wavfile,2);
        else
            raw2wav(wavfile);
    }

    return 0;
}
