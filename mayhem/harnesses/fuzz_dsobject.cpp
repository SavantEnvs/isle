// Fuzzes the SI object-chunk deserializer DeserializeDSObjectDispatch
// (LEGO1/omni/src/action/mxdsobject.cpp), which CreateStreamObject, MxDSBuffer and
// MxRAMStreamProvider call on the payload of each 'MxOb' chunk read from a .SI file. It reaches
// every MxDS*::Deserialize: object, action, media action, anim, sound, event, still, object action,
// and the multi/serial/parallel/select actions that recurse into their children.
// The input is the chunk payload, copied into an exactly-sized heap buffer like CreateStreamObject's
// `new MxU8[cksize]`, so reads past the chunk are reported.
//
// The omni singletons it reaches (Timer, VariableTable, the atom set) come from
// mayhem/harnesses/omni_singletons.cpp.
#include "mxdsobject.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < 2) {
		return -1; // DeserializeDSObjectDispatch reads the 16-bit object type unconditionally
	}
	MxU8* buf = new MxU8[size];
	memcpy(buf, data, size);
	MxU8* cursor = buf;
	MxDSObject* obj = DeserializeDSObjectDispatch(cursor, -1);
	delete obj;
	delete[] buf;
	return 0;
}
