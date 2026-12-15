// Compiles legoanim.cpp and legoanimscene.cpp as ONE translation unit. legoanim.cpp defines
// LegoAnimNodeData::Interpolate as `inline` and legoanimscene.cpp calls it; MSVC tolerates that
// across TUs, clang (correctly) emits no out-of-line copy, so the two must share a TU to link.
// Both upstream files are compiled unmodified.
#include "anim/legoanim.cpp"
#include "anim/legoanimscene.cpp"
