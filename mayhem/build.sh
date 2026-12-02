#!/usr/bin/env bash
#
# mayhem/build.sh — build hal's netlist core + parser plugins with the sanitizer/fuzz flags, then the
# libFuzzer harnesses in mayhem/harnesses/ (+ a -standalone reproducer each) and the selftest oracle.
# Runs in the commit image as `mayhem` in /mayhem. Re-runnable and offline: every dependency is an apt
# package baked into the image or vendored in deps/ (spdlog, igraph, ABC, nlohmann_json).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS

umask 022
cd "$SRC"
B="$SRC/mayhem/build-fuzz"     # gitignored (mayhem/.gitignore)
OUT="$SRC/mayhem/out"          # gitignored: fuzzers, standalones, selftest
mkdir -p "$B" "$OUT"

# 1) Upstream CMake build, only the libraries the harnesses use (netlist core + the four parser
#    plugins). GUI/Qt plugins and the python shell are off; the vendored ABC/igraph/spdlog build too.
#    RelWithDebInfo with its per-type flags replaced by -O1, so no -DNDEBUG (asserts stay live) and no
#    plain -g (which would be DWARF-5).
#    UBSan relaxation: -fno-sanitize=pointer-overflow, because system RapidJSON's internal::Stack
#    (inlined into every hal TU that reads JSON: .hal, .hgl, project files) does `stack_ + n` on a
#    still-null buffer on its first push, which halts every JSON input before any hal code runs.
#    ASan and every other UBSan check stay on and halting.
RELAX=""
case "$SANITIZER_FLAGS" in *undefined*) RELAX="-fno-sanitize=pointer-overflow" ;; esac
PFLAGS="$SANITIZER_FLAGS $RELAX $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
cmake -S "$SRC" -B "$B" -G Ninja -Wno-dev \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_C_FLAGS_RELWITHDEBINFO=-O1 -DCMAKE_CXX_FLAGS_RELWITHDEBINFO=-O1 \
  -DCMAKE_C_FLAGS="$PFLAGS" -DCMAKE_CXX_FLAGS="$PFLAGS" \
  -DUSE_VENDORED_PYBIND11=OFF \
  -DPL_GUI=OFF -DPL_PYTHON_SHELL=OFF -DPL_DOT_VIEWER=OFF -DPL_GEXF_WRITER=OFF \
  -DBUILD_TESTS=OFF -DBUILD_DOCUMENTATION=OFF -DENABLE_INSTALL_LDCONFIG=OFF
cmake --build "$B" -j"$MAYHEM_JOBS" --target netlist utilities verilog_parser vhdl_parser liberty_parser hgl_parser

# 2) Embed upstream's example gate library into the harnesses (the targets then read no absolute path).
GEN="$B/fuzz-gen"
mkdir -p "$GEN"
python3 - "$SRC/plugins/gate_libraries/definitions/example_library.hgl" "$GEN/example_library_hgl.h.tmp" <<'PY'
import sys
data = open(sys.argv[1], 'rb').read()
with open(sys.argv[2], 'w') as f:
    f.write('static const unsigned char example_library_hgl[] = {\n')
    for i in range(0, len(data), 16):
        f.write(','.join(str(b) for b in data[i:i+16]) + ',\n')
    f.write('};\nstatic const size_t example_library_hgl_len = %d;\n' % len(data))
PY
if ! cmp -s "$GEN/example_library_hgl.h.tmp" "$GEN/example_library_hgl.h"; then mv "$GEN/example_library_hgl.h.tmp" "$GEN/example_library_hgl.h"; else rm "$GEN/example_library_hgl.h.tmp"; fi

INC=(-I"$SRC/include" -I"$B" -I"$GEN" -I"$SRC/mayhem/harnesses"
     -I"$SRC/deps/spdlog-1.9.2/include" -I"$SRC/deps/nlohmann_json/include" -I"$SRC/deps/subprocess/include"
     -I"$SRC/plugins/verilog_parser/include" -I"$SRC/plugins/vhdl_parser/include"
     -I"$SRC/plugins/liberty_parser/include" -I"$SRC/plugins/hgl_parser/include" -I/usr/include/z3)
LIBDIR="$B/lib"
LIBS=("$LIBDIR/hal_plugins/verilog_parser.so" "$LIBDIR/hal_plugins/vhdl_parser.so"
      "$LIBDIR/hal_plugins/liberty_parser.so" "$LIBDIR/hal_plugins/hgl_parser.so"
      "$LIBDIR/libhal_netlist.so" "$LIBDIR/libhal_utilities.so"
      -Wl,-rpath,"$LIBDIR" -Wl,-rpath,"$LIBDIR/hal_plugins" -lz3 -lpthread -ldl)
CXXF=(-std=c++17 -O1 -DSPDLOG_COMPILED_LIB=1)

# hal's libraries locate their "installation" at load time (utils::get_base_directory: HAL_BASE_PATH,
# else the first parent of the executable's dir holding a `hal` entry) and die() without one, before
# main/LLVMFuzzerInitialize run. Mark $OUT as a hal bin dir so the binaries need no environment.
printf '#!/bin/sh\n# marker: lets hal binaries in this directory find their base path\nexit 0\n' > "$OUT/hal"
chmod 755 "$OUT/hal"

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$B/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"

for h in verilog_parser vhdl_parser liberty_parser hgl_parser hal_deserializer boolean_function; do
  src="$SRC/mayhem/harnesses/fuzz_$h.cpp"
  $CXX $SANITIZER_FLAGS $RELAX $DEBUG_FLAGS "${CXXF[@]}" "${INC[@]}" -c "$src" -o "$B/fuzz_$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$B/fuzz_$h.o" "$B/lsan_off.o" "${LIBS[@]}" -o "$OUT/fuzz_$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$B/fuzz_$h.o" "$B/standalone_main.o" "$B/lsan_off.o" "${LIBS[@]}" -o "$OUT/fuzz_$h-standalone"
done

# 3) The functional oracle (mayhem/harnesses/selftest.cpp): known-answer checks over the same
#    libraries. It links the build from step 1 (a second, unsanitized build of hal + ABC would double
#    the image build time); LeakSanitizer is off so only real memory errors/UB fail it.
$CXX $SANITIZER_FLAGS $RELAX $DEBUG_FLAGS $COVERAGE_FLAGS "${CXXF[@]}" "${INC[@]}" "$SRC/mayhem/harnesses/selftest.cpp" \
  "$B/lsan_off.o" "${LIBS[@]}" -o "$OUT/selftest"

ls -la "$OUT"
