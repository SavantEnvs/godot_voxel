#!/usr/bin/env bash
#
# mayhem/test.sh — runs upstream's expression parser unit test (tests/util/test_expression_parser.cpp)
# and known-answer checks on the FastNoise2 node tree decoder, all built by build.sh with normal flags.
# Each runner prints one "PASS <name>" line per completed check, which this script requires.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

passed=0; failed=0
# run_suite <runner> <test names...>: each test passes only if the runner exits 0 AND prints "PASS <name>".
run_suite() {
  local runner="$1"; shift
  local out rc
  if [ ! -x "$runner" ]; then
    echo "test.sh: $runner missing — run mayhem/build.sh first" >&2
    out=""; rc=127
  else
    out=$("$runner" 2>&1); rc=$?
    echo "$out"
  fi
  for t in "$@"; do
    if [ "$rc" -eq 0 ] && grep -qx "PASS $t" <<<"$out"; then
      passed=$((passed + 1))
    else
      echo "test.sh: FAIL $t" >&2
      failed=$((failed + 1))
    fi
  done
}
run_suite mayhem/build/run_expression_parser_tests test_expression_parser known_answer_checks
run_suite mayhem/build/run_fast_noise_2_tests constant_node doc_example_tree invalid_tree_rejected
emit_ctrf "zn-tests" "$passed" "$failed"
