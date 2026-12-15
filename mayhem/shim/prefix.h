// Force-included (-include) into every isle source the harnesses compile natively on Linux.
// isle targets 32-bit MSVC; this supplies the few MSVC CRT names the parser sources use.
#ifndef ISLE_MAYHEM_PREFIX_H
#define ISLE_MAYHEM_PREFIX_H
#include <ctype.h>
#include <string.h>
#include <strings.h>

#ifdef __cplusplus
inline char* strlwr(char* s) { for (char* p = s; *p; ++p) *p = (char) tolower((unsigned char) *p); return s; }
inline char* strupr(char* s) { for (char* p = s; *p; ++p) *p = (char) toupper((unsigned char) *p); return s; }
#include <stdio.h>
inline char* itoa(int v, char* buf, int radix) { snprintf(buf, 12, radix == 16 ? "%x" : "%d", v); return buf; }
#endif
#define strcmpi strcasecmp
#define stricmp strcasecmp
#define _stricmp strcasecmp
#define strnicmp strncasecmp
#define _strnicmp strncasecmp

// LEGO1/lego/sources/misc/legotypes.h types its "32-bit" file fields as long/unsigned long,
// which is 32 bits on the original Win32 target but 64 bits on LP64 Linux; every LegoStorage
// read of a 32-bit field would then consume 8 bytes and the on-disk format would be wrong.
// Pre-define its include guard with the ILP32 widths (all other typedefs unchanged).
#define __LEGOTYPES_H
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef SUCCESS
#define SUCCESS 0
#endif
#ifndef FAILURE
#define FAILURE -1
#endif
typedef char LegoS8;
typedef unsigned char LegoU8;
typedef short LegoS16;
typedef unsigned short LegoU16;
typedef int LegoS32;
typedef unsigned int LegoU32;
typedef float LegoFloat;
typedef char LegoChar;
typedef LegoU8 LegoBool;
typedef LegoS32 LegoTime;
typedef LegoS32 LegoResult;
#endif
