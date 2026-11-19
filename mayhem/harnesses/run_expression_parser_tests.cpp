// Runs upstream's own expression parser unit test (tests/util/test_expression_parser.cpp) outside
// Godot. Each ZN_TEST_ASSERT traps on failure; the marker line is only printed after the whole
// test ran, so test.sh can tell a passing run from a neutered one.
#include "../../tests/util/test_expression_parser.h"
#include "../../util/string/expression_parser.h"
#include <cstdio>

using namespace zylann::ExpressionParser;

static int known_answer_checks() {
	// Extra known-answer checks on the public API: constant folding and error reporting.
	int failures = 0;
	Result r = parse("(5 - 3)^2 + 1", zylann::Span<const Function>());
	if (r.error.id != ERROR_NONE || r.root == nullptr || r.root->type != Node::NUMBER ||
		static_cast<const NumberNode &>(*r.root).value != 5.f) {
		std::printf("FAIL constant folding of '(5 - 3)^2 + 1'\n");
		++failures;
	}
	Result bad = parse("1 2 3", zylann::Span<const Function>());
	if (bad.error.id == ERROR_NONE) {
		std::printf("FAIL expected error for '1 2 3'\n");
		++failures;
	}
	return failures;
}

int main() {
	zylann::tests::test_expression_parser();
	std::printf("PASS test_expression_parser\n");
	const int f = known_answer_checks();
	if (f == 0) {
		std::printf("PASS known_answer_checks\n");
	}
	return f == 0 ? 0 : 1;
}
