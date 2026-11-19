// Fuzzes the voxel graph Expression node's text parser (util/string/expression_parser.cpp).
// The expression string of a VoxelGraphFunction NODE_EXPRESSION comes from saved graph resources
// (.tres/.res), i.e. untrusted data. The function table mirrors the expression functions the
// graph NodeTypeDB registers (generators/graph/nodes/math_funcs.h: name + input count).
#include "../../util/string/expression_parser.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

using namespace zylann;
using namespace zylann::ExpressionParser;

static float f_sin(Span<const float> a) { return std::sin(a[0]); }
static float f_floor(Span<const float> a) { return std::floor(a[0]); }
static float f_abs(Span<const float> a) { return std::fabs(a[0]); }
static float f_sqrt(Span<const float> a) { return std::sqrt(a[0]); }
static float f_fract(Span<const float> a) { return a[0] - std::floor(a[0]); }
static float f_stepify(Span<const float> a) { return a[1] != 0.f ? std::floor(a[0] / a[1] + 0.5f) * a[1] : a[0]; }
static float f_wrap(Span<const float> a) { return a[1] != 0.f ? a[0] - a[1] * std::floor(a[0] / a[1]) : 0.f; }
static float f_min(Span<const float> a) { return a[0] < a[1] ? a[0] : a[1]; }
static float f_max(Span<const float> a) { return a[0] > a[1] ? a[0] : a[1]; }
static float f_clamp(Span<const float> a) { return a[0] < a[1] ? a[1] : (a[0] > a[2] ? a[2] : a[0]); }
static float f_lerp(Span<const float> a) { return a[0] + (a[1] - a[0]) * a[2]; }

static const Function k_functions[] = {
	{ "sin", 1, 0, f_sin },
	{ "floor", 1, 1, f_floor },
	{ "abs", 1, 2, f_abs },
	{ "sqrt", 1, 3, f_sqrt },
	{ "fract", 1, 4, f_fract },
	{ "stepify", 2, 5, f_stepify },
	{ "wrap", 2, 6, f_wrap },
	{ "min", 2, 7, f_min },
	{ "max", 2, 8, f_max },
	{ "clamp", 3, 9, f_clamp },
	{ "lerp", 3, 10, f_lerp },
};

static Span<const Function> functions() {
	return Span<const Function>(k_functions, sizeof(k_functions) / sizeof(k_functions[0]));
}

// Walks the AST the way the graph compiler's expand_input() does when it turns an Expression into
// graph nodes, evaluating it with x=y=z=1 (the module evaluates the same nodes per voxel).
static float evaluate(const Node &node, unsigned int depth) {
	switch (node.type) {
		case Node::NUMBER:
			return static_cast<const NumberNode &>(node).value;
		case Node::VARIABLE:
			return 1.f;
		case Node::OPERATOR: {
			const OperatorNode &op = static_cast<const OperatorNode &>(node);
			const float a = op.n0 != nullptr ? evaluate(*op.n0, depth + 1) : 0.f;
			const float b = op.n1 != nullptr ? evaluate(*op.n1, depth + 1) : 0.f;
			switch (op.op) {
				case OperatorNode::ADD:
					return a + b;
				case OperatorNode::SUBTRACT:
					return a - b;
				case OperatorNode::MULTIPLY:
					return a * b;
				case OperatorNode::DIVIDE:
					return a / b;
				case OperatorNode::POWER:
					return std::pow(a, b);
				default:
					return 0.f;
			}
		}
		case Node::FUNCTION: {
			const FunctionNode &fn = static_cast<const FunctionNode &>(node);
			const Function *f = find_function_by_id(fn.function_id, functions());
			if (f == nullptr) {
				return 0.f;
			}
			float args[4] = { 0.f, 0.f, 0.f, 0.f };
			for (unsigned int i = 0; i < f->argument_count && i < 4; ++i) {
				if (fn.args[i] != nullptr) {
					args[i] = evaluate(*fn.args[i], depth + 1);
				}
			}
			return f->func(Span<const float>(args, f->argument_count));
		}
		default:
			return 0.f;
	}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	// The parser works on a std::string_view; keep an owned copy alive while the tree refers to it.
	const std::string text(reinterpret_cast<const char *>(data), size);
	// Same sequence as VoxelGraphFunction::get_expression_variables() and the graph compiler's
	// expression expansion (generators/graph/voxel_graph_function.cpp, voxel_graph_compiler.cpp).
	Result result = parse(text, functions());
	if (result.error.id != ERROR_NONE) {
		const StdString msg = to_string(result.error);
		(void)msg;
		return 0;
	}
	if (result.root == nullptr) {
		return 0;
	}
	StdVector<std::string_view> variables;
	find_variables(*result.root, variables);
	volatile float v = evaluate(*result.root, 0);
	(void)v;
	(void)is_tree_equal(*result.root, *result.root, functions());
	return 0;
}
