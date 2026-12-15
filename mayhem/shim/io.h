// MSVC <io.h> stand-in for native Linux builds.
#pragma once
#include <sys/stat.h>
#include <unistd.h>
static inline long filelength(int fd) { struct stat st; return fstat(fd, &st) == 0 ? (long) st.st_size : -1L; }
