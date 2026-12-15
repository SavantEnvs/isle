// Fuzzes the texture reader LegoTexture::Read (LEGO1/lego/sources/misc/legotexture.cpp) and through
// it LegoImage::Read (palette + pixel data, and the square-resize path when p_square is set).
// The first input byte selects p_square; the rest is the texture data, read through LegoFile.
#include "legofile_input.h"
#include "misc/legoimage.h"
#include "misc/legotexture.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < 1) {
		return -1;
	}
	LegoU32 square = data[0] & 1;
	LegoFile file;
	if (!IsleOpenInput(file, data + 1, size - 1)) {
		return 0;
	}
	LegoTexture texture;
	texture.Read(&file, square);
	return 0;
}
