// Fuzzes the .SI interleaved-stream container as the game opens it: MxDSFile::Open
// (LEGO1/omni/src/stream/mxdsfile.cpp) walks the RIFF 'OMNI' form with MXIOINFO's own buffered
// mmio implementation (Descend/Ascend/Read/Seek, LEGO1/omni/src/stream/mxio.cpp), checks the 'MxHd'
// version header and loads the 'MxOf' object-offset table; then, for every offset in that table,
// CreateStreamObject (LEGO1/omni/src/action/mxdsobject.cpp) seeks to it, reads the 'MxSt'/'MxOb'
// chunk headers and deserializes the object (DeserializeDSObjectDispatch).
// The input is the .SI file, written to one scratch file per process (mkstemp under $TMPDIR) that
// MXIOINFO opens through the Win32 file API, mapped onto POSIX in mayhem/shim/windows.h.
// The omni singletons the deserializers reach come from mayhem/harnesses/omni_singletons.cpp.
#include "mxdsfile.h"
#include "mxdsobject.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static const char* ScratchPath()
{
	static char path[4096];
	if (!path[0]) {
		const char* dir = getenv("TMPDIR");
		if (!dir || !*dir) {
			dir = "/tmp";
		}
		snprintf(path, sizeof(path), "%s/isle-si-XXXXXX", dir);
		int fd = mkstemp(path);
		if (fd < 0) {
			perror("mkstemp");
			abort();
		}
		close(fd);
	}
	return path;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const char* path = ScratchPath();
	FILE* f = fopen(path, "wb");
	if (!f || (size && fwrite(data, 1, size, f) != size)) {
		abort();
	}
	fclose(f);

	MxDSFile file(path, 0);
	if (file.Open(OF_READ) != SUCCESS) {
		return 0;
	}
	MxLong count = file.GetLengthInDWords();
	for (MxLong i = 0; i < count && i < 0x7fff; i++) {
		MxDSObject* obj = CreateStreamObject(&file, (MxS16) i);
		delete obj;
	}
	file.Close();
	return 0;
}
