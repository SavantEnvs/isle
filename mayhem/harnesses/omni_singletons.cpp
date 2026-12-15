// The omni singletons the SI action deserializers reach, for the native fuzz/self-test build.
// In the game they come from the running MxOmni; here:
//  - MxOmni::GetInstance() / AtomSet(): no MxOmni is running, so they return NULL. MxAtomId
//    (LEGO1/omni/src/common/mxatom.cpp) checks for exactly that and then does nothing, as it does
//    in the game before MxOmni::Create.
//  - Timer(): a real MxTimer; its clock (timeGetTime, mayhem/shim/windows.h) is pinned to 0 so a
//    result depends only on the input (MxDSSelectAction seeds rand() from it).
//  - VariableTable(): a real, empty MxVariableTable; the deserializers only read from it, so no
//    state carries over between inputs.
#include "mxatom.h"
#include "mxmain.h"
#include "mxmisc.h"
#include "mxtimer.h"
#include "mxvariabletable.h"

MxOmni* MxOmni::GetInstance()
{
	return NULL;
}

MxAtomSet* AtomSet()
{
	return NULL;
}

MxTimer* Timer()
{
	static MxTimer* timer = new MxTimer();
	return timer;
}

MxVariableTable* VariableTable()
{
	static MxVariableTable* table = new MxVariableTable();
	return table;
}
