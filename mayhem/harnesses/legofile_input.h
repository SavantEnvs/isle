// Shared by the LegoStorage harnesses: hand the fuzz input to isle's own LegoFile reader.
// The bytes are written to one scratch file (mkstemp under $TMPDIR, created once per process and
// truncated/rewritten for every input), which LegoFile::Open(c_read) then reads exactly as the game
// reads its data files. LegoMemory is not used: it has no bounds and would over-read by design.
#pragma once
#include "misc/legostorage.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char* IsleScratchPath()
{
	static char path[4096];
	if (!path[0]) {
		const char* dir = getenv("TMPDIR");
		if (!dir || !*dir) {
			dir = "/tmp";
		}
		snprintf(path, sizeof(path), "%s/isle-fuzz-XXXXXX", dir);
		int fd = mkstemp(path);
		if (fd < 0) {
			perror("mkstemp");
			abort();
		}
		close(fd);
	}
	return path;
}

// Writes data to the scratch file and opens it with LegoFile (read mode). Returns false on I/O error.
static bool IsleOpenInput(LegoFile& p_file, const uint8_t* p_data, size_t p_size)
{
	const char* path = IsleScratchPath();
	FILE* f = fopen(path, "wb");
	if (!f) {
		abort();
	}
	if (p_size && fwrite(p_data, 1, p_size, f) != p_size) {
		abort();
	}
	fclose(f);
	return p_file.Open(path, LegoFile::c_read) == SUCCESS;
}
