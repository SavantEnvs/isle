// MSVC <conio.h> stand-in for native Linux builds (modeldb.cpp includes it; nothing it reads uses it).
#pragma once
#include <stdio.h>
static inline int _getch(void) { return getchar(); }
