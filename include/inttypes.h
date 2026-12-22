/*
 *  inttypes.h - format specifiers for the fixed-width types
 *
 *  Only the printf / scanf format macros are provided.
 *  Classic intmax_t is long long on every CPU. PRI*MAX and SCN*MAX
 *  are the long-long forms on every CPU, matching that type.
 *  8080, 8085, gbz80, and vm1 printf have no 64-bit number conversion.
 *  There %ll reads a long long and prints the low 32 bits: a value
 *  that fits in a long prints correctly, and a wider value does not.
 *  Classic scanf %ll stores eight bytes, a sign- or zero-extension of
 *  its 32-bit accumulator. It does not accumulate a 64-bit magnitude.
 *  PRI*64 stays undefined on 8080, 8085, gbz80, and vm1: those macros
 *  name the full-width conversion, which those libraries do not have.
 *  imaxabs, imaxdiv, strtoimax and strtoumax do not exist.
 */

#ifndef __INTTYPES_H__
#define __INTTYPES_H__

#include <stdint.h>

// PRINTF FORMAT SPECIFIERS
//
// The classic printf has no %i, which prints the same as %d, so PRIi* use d.

#define PRId8          "d"
#define PRId16         "d"
#define PRId32         "ld"

#define PRIi8          "d"
#define PRIi16         "d"
#define PRIi32         "ld"

#define PRIdLEAST8     "d"
#define PRIdLEAST16    "d"
#define PRIdLEAST32    "ld"

#define PRIiLEAST8     "d"
#define PRIiLEAST16    "d"
#define PRIiLEAST32    "ld"

#define PRIdFAST8      "d"
#define PRIdFAST16     "d"
#define PRIdFAST32     "ld"

#define PRIiFAST8      "d"
#define PRIiFAST16     "d"
#define PRIiFAST32     "ld"

#define PRIdMAX        "lld"
#define PRIiMAX        "lld"

#define PRIdPTR        "d"
#define PRIiPTR        "d"

#define PRIo8          "o"
#define PRIo16         "o"
#define PRIo32         "lo"

#define PRIu8          "u"
#define PRIu16         "u"
#define PRIu32         "lu"

#define PRIx8          "x"
#define PRIx16         "x"
#define PRIx32         "lx"

#define PRIX8          "X"
#define PRIX16         "X"
#define PRIX32         "lX"

#define PRIoLEAST8     "o"
#define PRIoLEAST16    "o"
#define PRIoLEAST32    "lo"

#define PRIuLEAST8     "u"
#define PRIuLEAST16    "u"
#define PRIuLEAST32    "lu"

#define PRIxLEAST8     "x"
#define PRIxLEAST16    "x"
#define PRIxLEAST32    "lx"

#define PRIXLEAST8     "X"
#define PRIXLEAST16    "X"
#define PRIXLEAST32    "lX"

#define PRIoFAST8      "o"
#define PRIoFAST16     "o"
#define PRIoFAST32     "lo"

#define PRIuFAST8      "u"
#define PRIuFAST16     "u"
#define PRIuFAST32     "lu"

#define PRIxFAST8      "x"
#define PRIxFAST16     "x"
#define PRIxFAST32     "lx"

#define PRIXFAST8      "X"
#define PRIXFAST16     "X"
#define PRIXFAST32     "lX"

#define PRIoMAX        "llo"
#define PRIuMAX        "llu"
#define PRIxMAX        "llx"
#define PRIXMAX        "llX"

#define PRIoPTR        "o"
#define PRIuPTR        "u"
#define PRIxPTR        "x"
#define PRIXPTR        "X"

#if !defined(__8080) && !defined(__GBZ80) && !defined(__8085) && !defined(__VM1)

// 64-bit conversions. Needs the printf option for them:
//   -pragma-define:CLIB_OPT_PRINTF_2=0x11f
// (0x01 d, 0x02 u, 0x04 x, 0x08 X, 0x10 o, 0x100 B). There is no scanf equivalent.

#define PRId64         "lld"
#define PRIi64         "lld"
#define PRIdLEAST64    "lld"
#define PRIiLEAST64    "lld"
#define PRIdFAST64     "lld"
#define PRIiFAST64     "lld"

#define PRIo64         "llo"
#define PRIu64         "llu"
#define PRIx64         "llx"
#define PRIX64         "llX"
#define PRIoLEAST64    "llo"
#define PRIuLEAST64    "llu"
#define PRIxLEAST64    "llx"
#define PRIXLEAST64    "llX"
#define PRIoFAST64     "llo"
#define PRIuFAST64     "llu"
#define PRIxFAST64     "llx"
#define PRIXFAST64     "llX"

#endif

// SCANF FORMAT SPECIFIERS

#define SCNd8          "d"
#define SCNd16         "d"
#define SCNd32         "ld"

#define SCNi8          "i"
#define SCNi16         "i"
#define SCNi32         "li"

#define SCNdLEAST8     "d"
#define SCNdLEAST16    "d"
#define SCNdLEAST32    "ld"

#define SCNiLEAST8     "i"
#define SCNiLEAST16    "i"
#define SCNiLEAST32    "li"

#define SCNdFAST8      "d"
#define SCNdFAST16     "d"
#define SCNdFAST32     "ld"

#define SCNiFAST8      "i"
#define SCNiFAST16     "i"
#define SCNiFAST32     "li"

#define SCNdMAX        "lld"
#define SCNiMAX        "lli"

#define SCNdPTR        "d"
#define SCNiPTR        "i"

#define SCNo8          "o"
#define SCNo16         "o"
#define SCNo32         "lo"

#define SCNu8          "u"
#define SCNu16         "u"
#define SCNu32         "lu"

#define SCNx8          "x"
#define SCNx16         "x"
#define SCNx32         "lx"

#define SCNoLEAST8     "o"
#define SCNoLEAST16    "o"
#define SCNoLEAST32    "lo"

#define SCNuLEAST8     "u"
#define SCNuLEAST16    "u"
#define SCNuLEAST32    "lu"

#define SCNxLEAST8     "x"
#define SCNxLEAST16    "x"
#define SCNxLEAST32    "lx"

#define SCNoFAST8      "o"
#define SCNoFAST16     "o"
#define SCNoFAST32     "lo"

#define SCNuFAST8      "u"
#define SCNuFAST16     "u"
#define SCNuFAST32     "lu"

#define SCNxFAST8      "x"
#define SCNxFAST16     "x"
#define SCNxFAST32     "lx"

#define SCNoMAX        "llo"
#define SCNuMAX        "llu"
#define SCNxMAX        "llx"

#define SCNoPTR        "o"
#define SCNuPTR        "u"
#define SCNxPTR        "x"

#endif
