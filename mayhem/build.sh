#!/usr/bin/env bash
#
# mayhem/build.sh — build isle's data-file parser fuzz harnesses natively on Linux.
#
# isle (LEGO Island decompilation) only builds as a 32-bit Windows DLL (MSVC 4.2 / MinGW +
# DirectX 5), which cannot be built here. Its data-file parsers, however, are plain C++: this
# script compiles those upstream sources directly (unmodified), with a small MSVC-CRT shim in
# mayhem/shim (force-included prefix.h + conio.h/io.h stand-ins), instrumented with
# $SANITIZER_FLAGS, and links them into one libFuzzer harness + one standalone reproducer per
# target. It also builds the known-answer self-test (normal flags) that mayhem/test.sh runs.
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
OUT="$SRC/build-mayhem"          # gitignored by upstream's /build* rule
mkdir -p "$OUT/fuzz" "$OUT/test"

# COMPAT_MODE is upstream's own switch for compilers newer than MSVC 4.2 (util/compat.h);
# -fdeclspec accepts the __declspec(dllexport) in omni headers.
# Old C++ (1997 for-scope etc.) needs -fpermissive-like leniency; clang spells it as warnings.
CXXSTD="-std=gnu++14 -w -fno-strict-aliasing"
INC="-DCOMPAT_MODE -fdeclspec -I$SRC/mayhem/shim -include $SRC/mayhem/shim/prefix.h -I$SRC/util -I$SRC/LEGO1 \
 -I$SRC/LEGO1/omni/include -I$SRC/LEGO1/lego/sources -I$SRC/3rdparty/vec"

L=LEGO1/lego/sources
OMNI="LEGO1/omni/src/common/mxstring.cpp LEGO1/omni/src/common/mxcore.cpp"
SRC_MODELDB="LEGO1/modeldb/modeldb.cpp $OMNI"
SRC_STORAGE="$L/misc/legostorage.cpp $L/misc/legotree.cpp $L/misc/legoimage.cpp $L/misc/legotexture.cpp"
SRC_ANIM="mayhem/harnesses/legoanim_unity.cpp $SRC_STORAGE $OMNI"
SRC_TEXTURE="$SRC_STORAGE $OMNI"
SRC_MESH="$L/shape/legomesh.cpp $L/shape/legocolor.cpp $L/shape/legobox.cpp $L/shape/legosphere.cpp \
 $L/shape/legovertex.cpp $SRC_STORAGE $OMNI"
SRC_FLIC="LEGO1/omni/src/video/flic.cpp"
# mxdsstreamingaction.cpp is left out: it is the stream controller's runtime action (MxDSBuffer), not
# a type DeserializeDSObjectDispatch creates.
SRC_DSOBJ="$(ls LEGO1/omni/src/action/*.cpp | grep -v -e /mxdsaction.cpp -e /mxdsstreamingaction.cpp) mayhem/harnesses/omni_action_unity.cpp \
 mayhem/harnesses/omni_singletons.cpp LEGO1/omni/src/common/mxtimer.cpp LEGO1/omni/src/common/mxvariable.cpp \
 LEGO1/omni/src/common/mxvariabletable.cpp LEGO1/omni/src/common/mxatom.cpp $OMNI"
SRC_SIFILE="LEGO1/omni/src/stream/mxdsfile.cpp LEGO1/omni/src/stream/mxio.cpp $SRC_DSOBJ"
ALL_SRCS=$(printf '%s\n' $SRC_MODELDB $SRC_ANIM $SRC_MESH $SRC_FLIC $SRC_SIFILE | sort -u)

objs() { local dir="$1"; shift; for s in "$@"; do printf '%s/%s.o ' "$dir" "$(echo "$s" | tr / _)"; done; }

# 1) The upstream parser sources, instrumented (fuzz build). -fsanitize=fuzzer-no-link adds the SanCov
#    edge instrumentation to the project objects themselves (unconditionally, also with no sanitizers):
#    $LIB_FUZZING_ENGINE only instruments the TU it is linked into.
COV_FLAGS="-fsanitize=fuzzer-no-link"
FUZZ_FLAGS="$SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS -O1 $CXXSTD $INC"
for s in $ALL_SRCS; do
  o="$OUT/fuzz/$(echo "$s" | tr / _).o"
  extra=""
  # The SI deserializers read 32-bit and double fields straight from unaligned byte offsets
  # (*(double*) p_source), which the original x86 target tolerates; UBSan's alignment check would
  # fire on every action, so only it is relaxed, only for these files (ASan + the rest of UBSan stay).
  case "$s" in LEGO1/omni/src/action/*|mayhem/harnesses/omni_action_unity.cpp) extra="-fno-sanitize=alignment" ;; esac
  # mxdsobject.cpp also holds CreateStreamObject, whose MxDSFile calls UBSan's vptr check would
  # type-check against MxDSFile's typeinfo, which lives with the Win32 file I/O (mxdsfile.cpp/mxio.cpp)
  # that fuzz_dsobject does not link. vptr stays on in every other file (incl. the multi/select actions that
  # cast their children).
  # mxdsfile.cpp likewise: MxDSSource::ReadToBuffer (inline, mxdssource.h) type-checks MxDSBuffer,
  # whose streaming code (threads, MxOmni) is not built; MxDSFile never calls it here.
  case "$s" in LEGO1/omni/src/action/mxdsobject.cpp|LEGO1/omni/src/stream/mxdsfile.cpp) extra="$extra -fno-sanitize=vptr" ;; esac
  echo "CXX $s"
  # shellcheck disable=SC2086
  $CXX $FUZZ_FLAGS $extra -c "$s" -o "$o" &
  while [ "$(jobs -rp | wc -l)" -ge "$MAYHEM_JOBS" ]; do wait -n; done
done
wait
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OUT/fuzz/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/fuzz/standalone_main.o"

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
link() {
  local name="$1"; shift
  local lib; lib=$(objs "$OUT/fuzz" "$@")
  local hflags=""
  # fuzz_sifile owns an MxDSFile, so it emits MxDSSource's inline vtable too (see mxdsfile.cpp above).
  [ "$name" = fuzz_sifile ] && hflags="-fno-sanitize=vptr"
  # shellcheck disable=SC2086
  $CXX $FUZZ_FLAGS $hflags -c "mayhem/harnesses/$name.cpp" -o "$OUT/fuzz/$name.o"
  # shellcheck disable=SC2086
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/fuzz/$name.o" $lib "$OUT/fuzz/lsan_off.o" -o "$SRC/$name"
  # shellcheck disable=SC2086
  $CXX $SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS "$OUT/fuzz/standalone_main.o" "$OUT/fuzz/$name.o" $lib "$OUT/fuzz/lsan_off.o" \
    -o "$SRC/$name-standalone"
  echo "built $SRC/$name"
}
# shellcheck disable=SC2086
link fuzz_modeldb $SRC_MODELDB
# shellcheck disable=SC2086
link fuzz_anim $SRC_ANIM
# shellcheck disable=SC2086
link fuzz_texture $SRC_TEXTURE
# shellcheck disable=SC2086
link fuzz_mesh $SRC_MESH
# shellcheck disable=SC2086
link fuzz_flic $SRC_FLIC
# shellcheck disable=SC2086
link fuzz_dsobject $SRC_DSOBJ
# shellcheck disable=SC2086
link fuzz_sifile $SRC_SIFILE

# 3) Known-answer self-test over the same upstream readers/writers, NORMAL flags (no sanitizers).
TEST_SRCS=$(printf '%s\n' $SRC_MODELDB $SRC_ANIM $SRC_MESH $SRC_FLIC $SRC_SIFILE | sort -u)
# shellcheck disable=SC2086
$CXX -O1 $CXXSTD $INC $COVERAGE_FLAGS mayhem/selftest/isle_selftest.cpp $TEST_SRCS -o "$OUT/test/isle_selftest"
echo "built $OUT/test/isle_selftest"
