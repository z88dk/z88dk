/* ABC800 UFD-DOS ABS packager with optional disk-image output. */
#include "appmake.h"
#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>

#define ABS_RECORD_SIZE 253U
#define ABS_HEADER_SIZE 7U
#define ABS_SEGMENT_OVERHEAD (ABS_HEADER_SIZE + 1U)
#define ABS_TERMINATOR_SIZE 2U
#define ABS_MIN_SPACE (ABS_SEGMENT_OVERHEAD + 1U + ABS_TERMINATOR_SIZE)
#define ABS_STUB_ADDR 0xC700U
#define ABS_STUB_SIZE 9U
#define ABC_RECORD_OVERHEAD 3u
#define ABC_MAX_CLUSTERS (239u * 8u)

static char *binname, *crtfile, *outfile, *format_name;
static int origin = -1;
static char container_dsk, container_ana, container_imd, container_td0, container_raw, help;

option_t abc800_options[] = {
    { 'h', "help", "Display this help", OPT_BOOL, &help },
    { 'b', "binfile", "Linked binary file", OPT_STR, &binname },
    { 'c', "crt0file", "crt0 file used in linking", OPT_STR, &crtfile },
    { 'o', "output", "Name of output ABS file", OPT_STR, &outfile },
    { 0, "org", "Origin of the binary", OPT_INT, &origin },
    { 'f', "format", "Disk geometry (default: abc832)", OPT_STR, &format_name },
    { 0, "dsk", "CPC extended DSK", OPT_BOOL, &container_dsk },
    { 0, "ana", "Anadisk", OPT_BOOL, &container_ana },
    { 0, "imd", "ImageDisk", OPT_BOOL, &container_imd },
    { 0, "td0", "TeleDisk", OPT_BOOL, &container_td0 },
    { 0, "raw", "Raw disk image", OPT_BOOL, &container_raw },
    { 0, NULL, NULL, OPT_NONE, NULL }
};


static const disc_spec formats[] = {
    {
        .name = "sssd",
        .disk_mode = MFM250,
        .sectors_per_track = 8,
        .tracks = 40,
        .sides = 1,
        .sector_size = 256,
        .gap3_length = 0x17,
        .filler_byte = 0xe5,
        .first_sector_offset = 1,
        .alternate_sides = 0,
        .cluster_size = 256,
        .ufd_syssec = 6,
        .ufd_dirsec = 8
    },
    /* Also known as FD2D, MO, or ABC830. */
    {
        .name = "ssdd",
        .disk_mode = MFM250,
        .sectors_per_track = 16,
        .tracks = 40,
        .sides = 1,
        .sector_size = 256,
        .gap3_length = 0x17,
        .filler_byte = 0xe5,
        .first_sector_offset = 1,
        .alternate_sides = 0,
        .cluster_size = 256,
        .ufd_syssec = 6,
        .ufd_dirsec = 8
    },
    {
        .name = "dsdd",
        .disk_mode = MFM250,
        .sectors_per_track = 16,
        .tracks = 40,
        .sides = 2,
        .sector_size = 256,
        .gap3_length = 0x17,
        .filler_byte = 0xe5,
        .first_sector_offset = 1,
        .alternate_sides = 0,
        .cluster_size = 256,
        .ufd_syssec = 6,
        .ufd_dirsec = 8
    },
    /* Also known as ABC834 or MF. */
    {
        .name = "abc832",
        .disk_mode = MFM250,
        .sectors_per_track = 16,
        .tracks = 80,
        .sides = 2,
        .sector_size = 256,
        .gap3_length = 0x17,
        .filler_byte = 0xe5,
        .first_sector_offset = 1,
        .alternate_sides = 0,
        .cluster_size = 1024,
        .ufd_syssec = 14,
        .ufd_dirsec = 16
    },
    {
        .name = "abc832-old",
        .disk_mode = MFM250,
        .sectors_per_track = 16,
        .tracks = 80,
        .sides = 2,
        .sector_size = 256,
        .gap3_length = 0x17,
        .filler_byte = 0xe5,
        .first_sector_offset = 1,
        .alternate_sides = 0,
        .cluster_size = 1024,
        .ufd_syssec = 14,
        .ufd_dirsec = 8
    },
    {
        .name = "abc838",
        .disk_mode = MFM250,
        .sectors_per_track = 26,
        .tracks = 77,
        .sides = 2,
        .sector_size = 256,
        .gap3_length = 0x17,
        .filler_byte = 0xe5,
        .first_sector_offset = 1,
        .alternate_sides = 0,
        .cluster_size = 1024,
        .ufd_syssec = 6,
        .ufd_dirsec = 8
    },
    /* Also known as ABC838-UFD. */
    {
        .name = "sf",
        .disk_mode = MFM250,
        .sectors_per_track = 26,
        .tracks = 77,
        .sides = 2,
        .sector_size = 256,
        .gap3_length = 0x17,
        .filler_byte = 0xe5,
        .first_sector_offset = 1,
        .alternate_sides = 0,
        .cluster_size = 1024,
        .ufd_syssec = 14,
        .ufd_dirsec = 16
    },
    {
        .name = "hd",
        .disk_mode = MFM250,
        .sectors_per_track = 32,
        .tracks = 238,
        .sides = 8,
        .sector_size = 256,
        .gap3_length = 0x17,
        .filler_byte = 0xe5,
        .first_sector_offset = 1,
        .alternate_sides = 0,
        .cluster_size = 8192,
        .ufd_syssec = 14,
        .ufd_dirsec = 16
    },
    {
        .name = "rom",
        .disk_mode = MFM250,
        .sectors_per_track = 16,
        .tracks = 48,
        .sides = 1,
        .sector_size = 256,
        .gap3_length = 0x17,
        .filler_byte = 0xe5,
        .first_sector_offset = 1,
        .alternate_sides = 0,
        .cluster_size = 256,
        .ufd_syssec = 6,
        .ufd_dirsec = 8
    },
    { NULL }
};


static void abs_byte(FILE *out, unsigned int value)
{
    if (fputc((int)(value & 255U), out) == EOF)
        exit_log(1, "Error writing ABS file\n");
}

static void abs_padding(FILE *out, unsigned int count)
{
    while (count--) abs_byte(out, 0);
}

static void abs_header(FILE *out, unsigned int addr, unsigned int length)
{
    unsigned int high = (addr >> 8) & 255U;
    unsigned int low = addr & 255U;
    abs_byte(out, 0x00);
    abs_byte(out, length);
    abs_byte(out, 0x00);
    abs_byte(out, high);
    abs_byte(out, high ^ 255U);
    abs_byte(out, low);
    abs_byte(out, low ^ 255U);
}

static void abs_close_record(FILE *out, unsigned int *space)
{
    if (*space < ABS_TERMINATOR_SIZE)
        exit_log(1, "Internal ABS record terminator overflow\n");
    abs_byte(out, 0xFF);
    abs_byte(out, 0x00);
    abs_padding(out, *space - ABS_TERMINATOR_SIZE);
    *space = ABS_RECORD_SIZE;
}

static void abs_memory_segment(FILE *out, unsigned int addr,
                               const unsigned char *data,
                               unsigned int length, unsigned int *space)
{
    unsigned int i, checksum = 0;
    if (length > 255U || ABS_SEGMENT_OVERHEAD + length + ABS_TERMINATOR_SIZE > *space)
        exit_log(1, "Internal ABS segment overflow\n");
    abs_header(out, addr, length);
    for (i = 0; i < length; i++) {
        abs_byte(out, data[i]);
        checksum = (checksum + data[i]) & 255U;
    }
    abs_byte(out, checksum);
    *space -= ABS_SEGMENT_OVERHEAD + length;
    if (*space < ABS_MIN_SPACE) abs_close_record(out, space);
}

static void abs_segment(FILE *in, FILE *out, unsigned int addr,
                        unsigned int length, unsigned int *space)
{
    unsigned int i, checksum = 0;
    if (length > 255U || ABS_SEGMENT_OVERHEAD + length + ABS_TERMINATOR_SIZE > *space)
        exit_log(1, "Internal ABS segment overflow\n");
    abs_header(out, addr, length);
    for (i = 0; i < length; i++) {
        int c = fgetc(in);
        if (c == EOF) exit_log(1, "Error reading input binary\n");
        abs_byte(out, (unsigned int)c);
        checksum = (checksum + (unsigned int)c) & 255U;
    }
    abs_byte(out, checksum);
    *space -= ABS_SEGMENT_OVERHEAD + length;
    if (*space < ABS_MIN_SPACE) abs_close_record(out, space);
}

static void makeabs(FILE *in, FILE *out, unsigned int addr, size_t length)
{
    unsigned int space = ABS_RECORD_SIZE;
    size_t done = 0;
    unsigned char stub[ABS_STUB_SIZE] = {
        0xCD, 0x00, 0x00, 0xE5, 0x00, 0x00, 0x00, 0xE1, 0xC9
    };
    if (addr < ABS_STUB_ADDR + 16U || addr > 0xFFFFU)
        exit_log(1, "ABS origin must be >= C710h\n");
    if (length == 0 || length > 65536UL - addr)
        exit_log(1, "ABS binary is empty or exceeds 16-bit address space\n");
    stub[1] = (unsigned char)(addr & 255U);
    stub[2] = (unsigned char)((addr >> 8) & 255U);
    abs_memory_segment(out, ABS_STUB_ADDR, stub, ABS_STUB_SIZE, &space);
    while (done < length) {
        unsigned int available, chunk;
        size_t remaining = length - done;
        if (space < ABS_MIN_SPACE) abs_close_record(out, &space);
        available = space - ABS_SEGMENT_OVERHEAD - ABS_TERMINATOR_SIZE;
        if (available > 255U) available = 255U;
        chunk = remaining < available ? (unsigned int)remaining : available;
        if (chunk == 0) exit_log(1, "Internal ABS zero-length data segment\n");
        abs_segment(in, out, addr + (unsigned int)done, chunk, &space);
        done += chunk;
    }
    if (space < ABS_SEGMENT_OVERHEAD + ABS_TERMINATOR_SIZE)
        abs_close_record(out, &space);
    abs_segment(in, out, ABS_STUB_ADDR, 0, &space);
    if (space != ABS_RECORD_SIZE) abs_close_record(out, &space);
}

static const disc_spec *find_format(const char *name)
{
    const disc_spec *f;
    for (f = formats; f->name; ++f)
        if (!strcmp(f->name, name)) return f;
    return NULL;
}

static void dump_formats(void)
{
    const disc_spec *f;

    puts("Supported geometries (filesystem writer available for abc832 only):");

    for (f = formats; f->name; ++f)
        printf(" %-11s %u tracks, %u sides, %u sectors/track\n",
               f->name, f->tracks, f->sides, f->sectors_per_track);
}

static void abc_name(uint8_t *dst, const char *path)
{
    const char *base = path, *p, *dot;
    size_t i, n;
    for (p = path; *p; ++p)
        if (*p == '/' || *p == '\\') base = p + 1;
    dot = strrchr(base, '.');
    if (dot == base) dot = NULL;
    n = dot ? (size_t)(dot - base) : strlen(base);
    if (!n || n > 8 || (dot && (strlen(dot + 1) == 0 || strlen(dot + 1) > 3)))
        exit_log(1, "Filename must be 1-8 characters plus optional 1-3 character extension\n");
    memset(dst, ' ', 11);
    for (i = 0; i < n; ++i) dst[i] = (uint8_t)toupper((unsigned char)base[i]);
    if (dot)
        for (i = 0; i < 3 && dot[i + 1]; ++i)
            dst[8 + i] = (uint8_t)toupper((unsigned char)dot[i + 1]);
}

static void disk_output_name(char *dst, const char *absname, const char *extension)
{
    strcpy(dst, absname);
    suffix_change(dst, extension);
}

static void mark_cluster(uint8_t *bitmap, unsigned int cluster)
{
    bitmap[cluster >> 3] |= (uint8_t)(0x80u >> (cluster & 7u));
}

static int cluster_used(const uint8_t *bitmap, unsigned int cluster)
{
    return (bitmap[cluster >> 3] & (0x80u >> (cluster & 7u))) != 0;
}

static void format_filesystem(uint8_t *image, unsigned int sectors,
                              const disc_spec *fmt)
{
    const unsigned int sector_size = fmt->sector_size;
    const unsigned int cluster_sectors = fmt->cluster_size / sector_size;
    const unsigned int clusters = sectors / cluster_sectors;
    const unsigned int dir_sector = fmt->ufd_dirsec;
    uint8_t *sys = image + (size_t)fmt->ufd_syssec * sector_size;
    uint8_t *empty = image + (size_t)(fmt->ufd_syssec + 1u) * sector_size;
    unsigned int i, shift = 0, n = cluster_sectors;
    while (n > 1u) { ++shift; n >>= 1; }
    memset(image, 0xff, (size_t)sectors * sector_size);
    memset(sys, 0, sector_size);
    for (i = clusters; i < ABC_MAX_CLUSTERS; ++i) mark_cluster(sys, i);
    for (i = 0; i < (dir_sector + fmt->ufd_dirsec) / cluster_sectors; ++i)
        mark_cluster(sys, i);
    memset(sys + 239, 1, fmt->ufd_dirsec);
    memcpy(empty, sys, sector_size);
    empty[sector_size - 1u] = (uint8_t)shift;
    for (i = 0; i < fmt->ufd_dirsec; ++i) {
        uint8_t *p = image + (size_t)(dir_sector + i) * sector_size;
        memset(p, 0, 16);
        memset(p + 16, 0xff, sector_size - 16u);
    }
}

static unsigned int allocate_cluster(uint8_t *bitmap, unsigned int clusters)
{
    unsigned int i;
    for (i = 0; i < clusters; ++i)
        if (!cluster_used(bitmap, i)) {
            mark_cluster(bitmap, i);
            return i;
        }
    exit_log(1, "ABC832 disk full\n");
    return 0;
}

static void make_disk_images(const char *absname, const disc_spec *fmt)
{
    FILE *in;
    disc_handle *h;
    disc_spec spec;
    uint8_t *image, *sys, *dir, *header;
    char output[FILENAME_MAX + 1];
    long length;
    unsigned int sectors, clusters, cluster_sectors, payload_size, payload_blocks, blocks, needed_clusters;
    unsigned int first_cluster, current_cluster, previous_cluster, extent_count;
    unsigned int i, blockno, sector, track, head, sec, spt, sector_size;
    size_t got;

    /* The inherited filesystem writer has been verified for abc832 only. */
    if (strcmp(fmt->name, "abc832"))
        exit_log(1, "UFD-DOS filesystem writer supports abc832 only\n");
    sector_size = fmt->sector_size;
    if (sector_size <= ABC_RECORD_OVERHEAD || !fmt->cluster_size ||
        fmt->cluster_size % sector_size)
        exit_log(1, "Invalid ABC sector/cluster size\n");
    cluster_sectors = fmt->cluster_size / sector_size;
    if (cluster_sectors & (cluster_sectors - 1u))
        exit_log(1, "ABC cluster size must be a power-of-two number of sectors\n");
    payload_size = sector_size - ABC_RECORD_OVERHEAD;
    sectors = fmt->tracks * fmt->sides * fmt->sectors_per_track;
    clusters = sectors / cluster_sectors;
    spt = fmt->sectors_per_track;

    in = fopen(absname, "rb");
    if (!in) exit_log(1, "Cannot open ABS <%s>\n", absname);
    if (fseek(in, 0, SEEK_END) || (length = ftell(in)) < 0 || fseek(in, 0, SEEK_SET)) {
        fclose(in);
        exit_log(1, "Cannot determine ABS size\n");
    }
    if (!length) { fclose(in); exit_log(1, "Empty ABS is not supported\n"); }
    if ((unsigned long)length % payload_size) {
        fclose(in);
        exit_log(1, "ABS size is not a multiple of 253 bytes\n");
    }
    payload_blocks = (unsigned int)((unsigned long)length / payload_size);
    blocks = payload_blocks + 1u;
    needed_clusters = (blocks + cluster_sectors - 1u) / cluster_sectors;
    if (blocks > 65535u || needed_clusters > clusters - 8u) {
        fclose(in);
        exit_log(1, "Input too large for ABC832 filesystem\n");
    }
    if (needed_clusters > 32u) {
        fclose(in);
        exit_log(1, "This writer currently supports at most 32 clusters per file\n");
    }

    image = must_malloc((size_t)sectors * sector_size);
    format_filesystem(image, sectors, fmt);
    sys = image + (size_t)fmt->ufd_syssec * sector_size;
    first_cluster = allocate_cluster(sys, clusters);
    dir = image + (size_t)fmt->ufd_dirsec * sector_size + 16;
    dir[0] = (uint8_t)(first_cluster >> 3);
    dir[1] = (uint8_t)(first_cluster << 5);
    dir[2] = (uint8_t)blocks;
    dir[3] = (uint8_t)(blocks >> 8);
    abc_name(dir + 4, absname);
    dir[15] = 0xff;
    sys[239] = 2;

    header = image + (size_t)(first_cluster * cluster_sectors) * sector_size;
    memset(header, 0, sector_size);
    header[0] = 0x10;
    header[3] = 0xff;
    header[4] = (uint8_t)(first_cluster >> 3);
    header[5] = (uint8_t)(first_cluster << 5);
    header[6] = header[7] = 0xff;
    current_cluster = previous_cluster = first_cluster;
    extent_count = 1;
    for (blockno = 1; blockno < blocks; ++blockno) {
        unsigned int cluster_offset = blockno % cluster_sectors;
        if (!cluster_offset) {
            current_cluster = allocate_cluster(sys, clusters);
            if (current_cluster == previous_cluster + 1u && extent_count < 32u) {
                ++extent_count;
                header[5] = (uint8_t)((first_cluster << 5) | (extent_count - 1u));
            } else {
                fclose(in); free(image);
                exit_log(1, "Unexpected non-contiguous allocation\n");
            }
            previous_cluster = current_cluster;
        }
        sector = current_cluster * cluster_sectors + cluster_offset;
        {
            uint8_t *dst = image + (size_t)sector * sector_size;
            memset(dst, 0, sector_size);
            dst[0] = 0x10;
            dst[1] = (uint8_t)blockno;
            dst[2] = (uint8_t)(blockno >> 8);
            got = fread(dst + ABC_RECORD_OVERHEAD, 1, payload_size, in);
            if (got < payload_size) {
                fclose(in); free(image);
                exit_log(1, "Unexpected end of ABS input\n");
            }
        }
    }
    fclose(in);

    spec = *fmt;
    h = disc_create(&spec);
    if (!h) { free(image); exit_log(1, "Cannot create disk image\n"); }
    for (i = 0; i < sectors; ++i) {
        sec = i % spt;
        if (spec.alternate_sides) {
            track = i / (spt * spec.sides);
            head = (i / spt) % spec.sides;
        } else {
            track = (i / spt) % spec.tracks;
            head = i / (spt * spec.tracks);
        }
        disc_write_sector(h, track, sec, head, image + (size_t)i * sector_size);
    }
    if (container_dsk) {
        disk_output_name(output, absname, ".dsk");
        if (disc_write_edsk(h, output) < 0) exit_log(1, "Cannot write DSK <%s>\n", output);
    }
    if (container_raw) {
        disk_output_name(output, absname, ".raw");
        if (disc_write_raw(h, output) < 0) exit_log(1, "Cannot write RAW <%s>\n", output);
    }
    if (container_imd) {
        disk_output_name(output, absname, ".imd");
        if (disc_write_imd(h, output) < 0) exit_log(1, "Cannot write IMD <%s>\n", output);
    }
    if (container_ana) {
        disk_output_name(output, absname, ".ana");
        if (disc_write_anadisk(h, output) < 0) exit_log(1, "Cannot write Anadisk <%s>\n", output);
    }
    if (container_td0) {
        disk_output_name(output, absname, ".td0");
        if (disc_write_td0(h, output) < 0) exit_log(1, "Cannot write TD0 <%s>\n", output);
    }
    disc_free(h);
    free(image);
}

int abc800_exec(char *target)
{
    char filename[FILENAME_MAX + 1];
    FILE *in, *out;
    long size;
    int pos;
    const disc_spec *fmt = NULL;
    int want_disk = container_dsk || container_ana || container_imd || container_td0 || container_raw;

    if (help || binname == NULL || (crtfile == NULL && origin == -1)) return -1;

	if (want_disk) {
		if (!format_name) {
			dump_formats();
			return -1;
		}

		fmt = find_format(format_name);
		if (!fmt)
			exit_log(1, "Unknown ABC disk format <%s>\n", format_name);

		if (strcmp(fmt->name, "abc832"))
			exit_log(1, "UFD-DOS filesystem writer supports abc832 only\n");
	}

    pos = origin;
    if (pos == -1 && (pos = get_org_addr(crtfile)) == -1)
        exit_log(1, "Could not find parameter ZORG\n");
    if (outfile == NULL) {
        if (strlen(binname) > FILENAME_MAX) exit_log(1, "Output filename too long\n");
        strcpy(filename, binname);
        suffix_change(filename, ".abs");
    } else {
        if (strlen(outfile) > FILENAME_MAX) exit_log(1, "Output filename too long\n");
        strcpy(filename, outfile);
    }
    if (want_disk) {
        uint8_t name[11];
        abc_name(name, filename);
    }
    if ((in = fopen_bin(binname, crtfile)) == NULL)
        exit_log(1, "Cannot open input file %s\n", binname);
    if (fseek(in, 0, SEEK_END) != 0 ||
        (size = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        exit_log(1, "Cannot determine input size\n");
    }
    if ((out = fopen(filename, "wb")) == NULL) {
        fclose(in);
        exit_log(1, "Cannot create output file %s\n", filename);
    }
    makeabs(in, out, (unsigned int)pos, (size_t)size);
    if (fclose(in) != 0) exit_log(1, "Error closing input file\n");
    if (fclose(out) != 0) exit_log(1, "Error closing ABS file\n");
    if (want_disk) make_disk_images(filename, fmt);
    return 0;
}
