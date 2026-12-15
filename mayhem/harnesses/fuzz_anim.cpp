// Fuzzes the LEGO animation reader LegoAnim::Read (LEGO1/lego/sources/anim/legoanim.cpp): actor
// table, LegoTree/LegoAnimNodeData keys (translation/rotation/scale/morph) and, with p_parseScene,
// LegoAnimScene::Read. The first input byte selects p_parseScene (callers use both 0 and 1);
// the rest is the animation data, read through isle's LegoFile.
#include "anim/legoanim.h"
#include "legofile_input.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < 1) {
		return -1;
	}
	LegoS32 parseScene = data[0] & 1;
	LegoFile file;
	if (!IsleOpenInput(file, data + 1, size - 1)) {
		return 0;
	}
	LegoAnim anim;
	anim.Read(&file, parseScene);
	return 0;
}
