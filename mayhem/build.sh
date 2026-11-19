#!/usr/bin/env bash
#
# mayhem/build.sh — builds the engine-independent parts of the voxel module without Godot: the graph
# Expression parser (with the util/ string + text-writer code it depends on) and the bundled FastNoise2
# library the FastNoise2 resource decodes encoded node trees with; their fuzz harnesses; and the test
# runners mayhem/test.sh runs (upstream's expression-parser unit test + FastNoise2 known answers).
#
# Upstream only builds as a Godot engine module or GDExtension; the rest of the module needs Godot's
# core types (Vector3i, Variant, PackedByteArray, FileAccess). mayhem/shim/zn_standalone.h is
# force-included to give util/memory/memory.h and util/math/funcs.h their allocator / Math:: helpers,
# and mayhem/shim/log_shim.cpp replaces util/io/log.cpp (which prints through Godot's OS).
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

PROJECT_SOURCES=(
  util/string/expression_parser.cpp
  util/string/std_string.cpp
  util/string/format.cpp
  util/string/conv.cpp
  util/io/text_writer.cpp
  util/memory/std_allocator.cpp
  mayhem/shim/log_shim.cpp
)
COMMON_CXXFLAGS=(-std=c++17 -include "$SRC/mayhem/shim/zn_standalone.h")

# compile_set <outdir> <flags...> -- <sources...>
compile_set() {
  local out="$1"; shift
  local flags=()
  while [ "$1" != "--" ]; do flags+=("$1"); shift; done
  shift
  mkdir -p "$out"
  local objs=() pids=()
  for f in "$@"; do
    local o="$out/$(echo "$f" | tr '/' '_').o"
    objs+=("$o")
    $CXX "${COMMON_CXXFLAGS[@]}" "${flags[@]}" -c "$SRC/$f" -o "$o" &
    pids+=($!)
  done
  for p in "${pids[@]}"; do wait "$p"; done
  printf '%s\n' "${objs[@]}"
}

# 1) The project code, instrumented with the sanitizers (and SanCov via -fsanitize=fuzzer-no-link).
FUZZ_FLAGS=(-O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link)
mapfile -t FUZZ_OBJS < <(compile_set mayhem/build/fuzz "${FUZZ_FLAGS[@]}" -- "${PROJECT_SOURCES[@]}")
$CXX "${COMMON_CXXFLAGS[@]}" $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o mayhem/build/lsan_off.o

# 2) The harness: libFuzzer binary + standalone reproducer.
$CXX "${COMMON_CXXFLAGS[@]}" "${FUZZ_FLAGS[@]}" -c mayhem/harnesses/fuzz_expression_parser.cpp \
  -o mayhem/build/fuzz_expression_parser.o
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE mayhem/build/fuzz_expression_parser.o \
  "${FUZZ_OBJS[@]}" mayhem/build/lsan_off.o -o "$SRC/fuzz_expression_parser"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o mayhem/build/standalone_main.o
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS mayhem/build/fuzz_expression_parser.o mayhem/build/standalone_main.o \
  "${FUZZ_OBJS[@]}" mayhem/build/lsan_off.o -o "$SRC/fuzz_expression_parser-standalone"

# 2b) FastNoise2 (bundled thirdparty/fast_noise_2, which the module's FastNoise2 resource feeds the
#     encoded node tree to), built out of tree with its own CMake, instrumented, as a static library.
#     UBSan relaxed for this library only: `alignment` (Metadata.cpp GetFromDataStream reads ints through
#     an unaligned reinterpret_cast on every multi-byte field) and `signed-integer-overflow` (the noise
#     hash arithmetic overflows int by design) fire on every valid tree. ASan and the rest of UBSan stay on.
FN2_RELAX="-fno-sanitize=alignment,signed-integer-overflow"
cmake -S thirdparty/fast_noise_2 -B mayhem/build/fn2-fuzz -G Ninja -DCMAKE_BUILD_TYPE=None \
  -DFASTNOISE2_NOISETOOL=OFF -DFASTNOISE2_TESTS=OFF -DBUILD_SHARED_LIBS=OFF \
  -DCMAKE_CXX_FLAGS="${FUZZ_FLAGS[*]} $FN2_RELAX" >/dev/null
cmake --build mayhem/build/fn2-fuzz -j"$MAYHEM_JOBS"
FN2_INC=(-I"$SRC/thirdparty/fast_noise_2/include")
$CXX -std=c++17 "${FN2_INC[@]}" "${FUZZ_FLAGS[@]}" -c mayhem/harnesses/fuzz_fast_noise_2_node_tree.cpp \
  -o mayhem/build/fuzz_fast_noise_2_node_tree.o
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE mayhem/build/fuzz_fast_noise_2_node_tree.o \
  mayhem/build/fn2-fuzz/src/libFastNoise.a mayhem/build/lsan_off.o -o "$SRC/fuzz_fast_noise_2_node_tree"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS mayhem/build/fuzz_fast_noise_2_node_tree.o mayhem/build/standalone_main.o \
  mayhem/build/fn2-fuzz/src/libFastNoise.a mayhem/build/lsan_off.o -o "$SRC/fuzz_fast_noise_2_node_tree-standalone"

# 3) Upstream's expression parser unit test, with normal flags (functional oracle for test.sh).
TEST_FLAGS=(-O2 $COVERAGE_FLAGS)
mapfile -t TEST_OBJS < <(compile_set mayhem/build/test "${TEST_FLAGS[@]}" -- "${PROJECT_SOURCES[@]}" \
  tests/util/test_expression_parser.cpp mayhem/harnesses/run_expression_parser_tests.cpp)
$CXX $COVERAGE_FLAGS "${TEST_OBJS[@]}" -o mayhem/build/run_expression_parser_tests

#    FastNoise2 known-answer checks, against a normal (uninstrumented) FastNoise2 build.
cmake -S thirdparty/fast_noise_2 -B mayhem/build/fn2-test -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DFASTNOISE2_NOISETOOL=OFF -DFASTNOISE2_TESTS=OFF -DBUILD_SHARED_LIBS=OFF \
  -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" >/dev/null
cmake --build mayhem/build/fn2-test -j"$MAYHEM_JOBS"
$CXX -std=c++17 -O2 $COVERAGE_FLAGS "${FN2_INC[@]}" mayhem/harnesses/run_fast_noise_2_tests.cpp \
  mayhem/build/fn2-test/src/libFastNoise.a -o mayhem/build/run_fast_noise_2_tests

echo "build.sh: built fuzz_expression_parser, fuzz_fast_noise_2_node_tree (+ -standalone) and the test runners in mayhem/build/"
