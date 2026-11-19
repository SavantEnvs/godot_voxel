// Fuzzes the encoded node tree path of the module's FastNoise2 noise (util/noise/fast_noise_2.cpp):
// FastNoise2.set_encoded_node_tree(code) + update_generator() hands the string to
// FastNoise::NewFromEncodedNodeTree (bundled thirdparty/fast_noise_2), then the module samples it
// through GenSingle*, GenPositionArray* (series, padded to MIN_BUFFER_SIZE like the module does),
// GenUniformGrid* and GenTileable2D. The encoded tree is saved in noise resources (.tres), so it is
// untrusted data.
#include <FastNoise/FastNoise.h>
#include <cstddef>
#include <cstdint>
#include <string>

namespace {
// util/noise/fast_noise_2.h: MIN_BUFFER_SIZE
constexpr unsigned int MIN_BUFFER_SIZE = 16;
constexpr int SEED = 1337;
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	// FastNoise2::update_generator() refuses an empty string before calling FastNoise2
	// ("TODO FastNoise2 crashes if given an empty string"), and it passes a NUL-terminated
	// CharString, so the string ends at the first NUL.
	const std::string code(reinterpret_cast<const char *>(data), size);
	if (code.empty() || code[0] == '\0') {
		return -1;
	}
	FastNoise::SmartNode<> gen = FastNoise::NewFromEncodedNodeTree(code.c_str());
	if (!gen) {
		return 0;
	}

	volatile float sink = 0.f;
	// get_noise_2d_single / get_noise_3d_single
	sink = sink + gen->GenSingle2D(0.5f, -1.25f, SEED);
	sink = sink + gen->GenSingle3D(0.5f, -1.25f, 3.f, SEED);

	// get_noise_2d_series / get_noise_3d_series with a series shorter than MIN_BUFFER_SIZE
	float x[MIN_BUFFER_SIZE], y[MIN_BUFFER_SIZE], z[MIN_BUFFER_SIZE], n[MIN_BUFFER_SIZE];
	for (unsigned int i = 0; i < MIN_BUFFER_SIZE; ++i) {
		x[i] = float(i) * 0.75f;
		y[i] = float(i) * -1.5f;
		z[i] = float(i) * 0.25f;
		n[i] = 0.f;
	}
	gen->GenPositionArray2D(n, MIN_BUFFER_SIZE, x, y, 0, 0, SEED);
	gen->GenPositionArray3D(n, MIN_BUFFER_SIZE, x, y, z, 0, 0, 0, SEED);
	// ...and a longer one, which the module passes through unpadded. Its length is a multiple of the
	// widest SIMD width (16 floats): FastNoise2's AVX-512 path reads whole vectors past a shorter tail,
	// which would fault on every input regardless of the node tree.
	float lx[32], ly[32], lz[32], ln[32];
	for (unsigned int i = 0; i < 32; ++i) {
		lx[i] = float(i) * 2.f;
		ly[i] = float(i);
		lz[i] = -float(i);
	}
	gen->GenPositionArray2D(ln, 32, lx, ly, 0, 0, SEED);
	gen->GenPositionArray3D(ln, 32, lx, ly, lz, 0, 0, 0, SEED);

	// get_noise_2d_grid / get_noise_3d_grid / get_noise_2d_grid_tileable
	float grid[8 * 8 * 8];
	gen->GenUniformGrid2D(grid, -4, 3, 8, 8, 1.f, SEED);
	gen->GenUniformGrid3D(grid, -4, 3, 7, 8, 8, 8, 1.f, SEED);
	gen->GenTileable2D(grid, 8, 8, 1.f, SEED);
	sink = sink + n[0] + ln[0] + grid[0];
	(void)sink;
	return 0;
}
