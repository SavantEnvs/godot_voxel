// Forced-include shim: builds the engine-independent parts of the voxel module
// without Godot. memory.h only defines ZN_NEW/ZN_ALLOC for ZN_GODOT or
// ZN_GODOT_EXTENSION; this provides the plain C++ equivalents.
#ifndef ZN_STANDALONE_SHIM_H
#define ZN_STANDALONE_SHIM_H
#include <cstdint>
#include <cstdlib>
#include <new>
#define ZN_NEW(t) new t
#define ZN_DELETE(t) delete (t)
#define ZN_ALLOC(size) std::malloc(size)
#define ZN_REALLOC(p, size) std::realloc(p, size)
#define ZN_FREE(p) std::free(p)
// util/math/funcs.h calls a few of Godot's Math:: helpers (core/math/math_funcs.h).
// Plain <cmath> equivalents with the same semantics, so the header compiles without Godot.
#include <cmath>
namespace Math {
template <typename T> inline T abs(T x) { return std::abs(x); }
template <typename T> inline T atan(T x) { return std::atan(x); }
template <typename T> inline T atan2(T y, T x) { return std::atan2(y, x); }
template <typename T> inline T cos(T x) { return std::cos(x); }
template <typename T> inline T sin(T x) { return std::sin(x); }
template <typename T> inline T sqrt(T x) { return std::sqrt(x); }
template <typename T> inline T floor(T x) { return std::floor(x); }
template <typename T, typename U> inline T pow(T x, U y) { return std::pow(x, y); }
template <typename T> inline T lerp(T a, T b, T t) { return a + (b - a) * t; }
inline bool is_zero_approx(float s) { return std::fabs(s) < 0.00001f; }
inline bool is_zero_approx(double s) { return std::fabs(s) < 0.00001; }
inline bool is_equal_approx(float a, float b) {
	if (a == b) return true;
	float tol = 0.00001f * std::fabs(a);
	if (tol < 0.00001f) tol = 0.00001f;
	return std::fabs(a - b) < tol;
}
inline bool is_equal_approx(double a, double b) {
	if (a == b) return true;
	double tol = 0.00001 * std::fabs(a);
	if (tol < 0.00001) tol = 0.00001;
	return std::fabs(a - b) < tol;
}
inline bool is_equal_approx(float a, float b, float tol) { return a == b || std::fabs(a - b) < tol; }
inline bool is_equal_approx(double a, double b, double tol) { return a == b || std::fabs(a - b) < tol; }
template <typename T> inline T smoothstep(T from, T to, T s) {
	if (is_equal_approx(from, to)) return from;
	T x = (s - from) / (to - from);
	x = x < T(0) ? T(0) : (x > T(1) ? T(1) : x);
	return x * x * (T(3) - T(2) * x);
}
template <typename T> inline T snapped(T value, T step) {
	if (step != T(0)) value = std::floor(value / step + T(0.5)) * step;
	return value;
}
template <typename T> inline T wrapf(T value, T min, T max) {
	T range = max - min;
	if (is_zero_approx(range)) return min;
	T result = value - (range * std::floor((value - min) / range));
	if (is_equal_approx(result, max)) return min;
	return result;
}
template <typename T> inline T wrapi(T value, T min, T max) {
	T range = max - min;
	return range == 0 ? min : min + ((((value - min) % range) + range) % range);
}
} // namespace Math
#endif
