// Fuzzes the WORLD.WDB model database reader: ReadModelDbWorlds (LEGO1/modeldb/modeldb.cpp), which
// LegoWorldPresenter::LoadWorld calls on the game's WORLD.WDB. Reaches ModelDbPart::Read and
// ModelDbModel::Read (added in upstream 7f5ad98749), ModelDbPartList and MxString.
// The input is the file contents; it is exposed as a FILE* with fmemopen, as the game reads a FILE*.
#include "modeldb/modeldb.h"

#include <stdint.h>
#include <stdio.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size == 0) {
		return 0; // fmemopen rejects a zero-length buffer
	}
	FILE* f = fmemopen((void*) data, size, "rb");
	if (!f) {
		return 0;
	}
	ModelDbWorld* worlds = NULL;
	MxS32 numWorlds = 0;
	if (ReadModelDbWorlds(f, worlds, numWorlds) == SUCCESS) {
		// Same order as LegoWorldPresenter::LoadWorld: walk the parsed parts and models, then free.
		for (MxS32 i = 0; i < numWorlds; i++) {
			ModelDbPartListCursor cursor(worlds[i].m_partlist);
			ModelDbPart* part;
			while (cursor.Next(part)) {
				(void) part->m_roiName.GetData();
			}
		}
		FreeModelDbWorlds(worlds, numWorlds);
	}
	fclose(f);
	return 0;
}
