// Minimal <windows.h> stand-in for compiling LEGO1/omni/src/video/flic.cpp natively on Linux.
// Only the Win32 integer typedefs and the GDI DIB structs flic.cpp touches, with their Win32
// (ILP32) layouts: BYTE/WORD/DWORD are 8/16/32-bit, LONG is 32-bit.
#pragma once
#include <stdint.h>
#include <string.h>

typedef uint8_t BYTE;
typedef uint8_t byte;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef int32_t LONG;
typedef int BOOL;
typedef unsigned int UINT;
#define MAXLONG 0x7fffffff
// Opaque handle types named by omni headers (mxmain.h, mxcriticalsection.h); never dereferenced.
typedef void* HANDLE;
typedef void* HWND;
typedef void* HINSTANCE;
typedef struct { void* opaque[6]; } CRITICAL_SECTION;

#pragma pack(push, 2)
typedef struct tagBITMAPINFOHEADER {
	DWORD biSize;
	LONG biWidth;
	LONG biHeight;
	WORD biPlanes;
	WORD biBitCount;
	DWORD biCompression;
	DWORD biSizeImage;
	LONG biXPelsPerMeter;
	LONG biYPelsPerMeter;
	DWORD biClrUsed;
	DWORD biClrImportant;
} BITMAPINFOHEADER, *LPBITMAPINFOHEADER;
#pragma pack(pop)

typedef struct tagRGBQUAD {
	BYTE rgbBlue;
	BYTE rgbGreen;
	BYTE rgbRed;
	BYTE rgbReserved;
} RGBQUAD;

// winmm clock, used by MxTimer (LEGO1/omni/src/common/mxtimer.cpp). Fixed at 0 so a harness's
// result depends only on its input (MxDSSelectAction seeds rand() from the timer).
static inline DWORD timeGetTime(void) { return 0; }

// Declared only so LEGO1/omni/include/mxdsfile.h's inline CalcFileSize() compiles; never called.
DWORD GetFileSize(void* p_file, DWORD* p_high);

// Win32 16-bit-era file API that MXIOINFO (LEGO1/omni/src/stream/mxio.cpp) is written against,
// mapped 1:1 onto POSIX file descriptors (HFILE = fd). Only plain reads/writes/seeks on one file.
#include <fcntl.h>
#include <unistd.h>
typedef int HFILE;
#define HFILE_ERROR (-1)
#define OF_READ 0x0000
#define OF_WRITE 0x0001
#define OF_READWRITE 0x0002
#define OF_CREATE 0x1000
typedef struct {
	BYTE cBytes;
	BYTE fFixedDisk;
	WORD nErrCode;
	WORD Reserved1;
	WORD Reserved2;
	char szPathName[128];
} OFSTRUCT;
static inline HFILE OpenFile(const char* p_name, OFSTRUCT* p_of, UINT p_style)
{
	int mode = (p_style & OF_READWRITE) ? O_RDWR : (p_style & OF_WRITE) ? O_WRONLY : O_RDONLY;
	if (p_style & OF_CREATE) {
		mode |= O_CREAT | O_TRUNC;
	}
	(void) p_of;
	return open(p_name, mode, 0644);
}
static inline LONG _llseek(HFILE p_file, LONG p_offset, int p_origin) { return (LONG) lseek(p_file, p_offset, p_origin); }
static inline LONG _hread(HFILE p_file, void* p_buf, LONG p_len) { return (LONG) read(p_file, p_buf, p_len); }
static inline UINT _lread(HFILE p_file, void* p_buf, UINT p_len) { return (UINT) read(p_file, p_buf, p_len); }
static inline LONG _hwrite(HFILE p_file, const char* p_buf, LONG p_len) { return (LONG) write(p_file, p_buf, p_len); }
static inline UINT _lwrite(HFILE p_file, const char* p_buf, UINT p_len) { return (UINT) write(p_file, p_buf, p_len); }
static inline HFILE _lclose(HFILE p_file) { return close(p_file) == 0 ? 0 : HFILE_ERROR; }

// GUI: MxDSFile::ReadChunks reports a wrong SI version in a message box; there is no display.
#define MB_ICONERROR 0x10
static inline int MessageBox(void*, const char*, const char*, UINT) { return 0; }
