// Compiles mxdsaction.cpp together with realtime/vectorlength.inl.h, as legoanim.cpp does for
// itself: MxDSAction's Vector3 members need Vector3's inline virtuals (LenSquared, ...) emitted in
// the same TU, which MSVC tolerated across TUs and clang does not. Both files are upstream, unmodified.
#include "omni/src/action/mxdsaction.cpp"
#include "realtime/vectorlength.inl.h"
