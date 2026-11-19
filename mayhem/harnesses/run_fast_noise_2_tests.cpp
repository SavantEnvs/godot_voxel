// Known-answer checks for the FastNoise2 encoded node tree decoder the module uses
// (FastNoise2.set_encoded_node_tree -> FastNoise::NewFromEncodedNodeTree).
#include <FastNoise/FastNoise.h>
#include <cmath>
#include <cstdio>

static bool near(float a, float b) {
	return std::fabs(a - b) < 1e-5f;
}

int main() {
	int failures = 0;
	// "AAAAAIA/": node id 0 (Constant), value float 0x3F800000 = 1.0.
	{
		FastNoise::SmartNode<> g = FastNoise::NewFromEncodedNodeTree("AAAAAIA/");
		float grid[16];
		if (!g || !near(g->GenSingle2D(3.f, -7.f, 1337), 1.f) || !near(g->GenSingle3D(1.f, 2.f, 3.f, 0), 1.f)) {
			std::printf("FAIL constant_node\n");
			++failures;
		} else {
			g->GenUniformGrid2D(grid, 0, 0, 4, 4, 1.f, 1337);
			bool ok = true;
			for (float v : grid) {
				ok = ok && near(v, 1.f);
			}
			std::printf(ok ? "PASS constant_node\n" : "FAIL constant_node grid\n");
			failures += ok ? 0 : 1;
		}
	}
	// The example tree from FastNoise.h's documentation decodes, and its output is bounded noise.
	{
		FastNoise::SmartNode<> g = FastNoise::NewFromEncodedNodeTree("DQAFAAAAAAAAQAgAAAAAAD8AAAAAAA==");
		const float v = g ? g->GenSingle3D(0.3f, 0.7f, 1.1f, 1337) : NAN;
		if (!g || !std::isfinite(v) || std::fabs(v) > 2.f) {
			std::printf("FAIL doc_example_tree\n");
			++failures;
		} else {
			std::printf("PASS doc_example_tree\n");
		}
	}
	// A string that is not a node tree is rejected.
	{
		FastNoise::SmartNode<> g = FastNoise::NewFromEncodedNodeTree("not a tree");
		if (g) {
			std::printf("FAIL invalid_tree_rejected\n");
			++failures;
		} else {
			std::printf("PASS invalid_tree_rejected\n");
		}
	}
	return failures == 0 ? 0 : 1;
}
