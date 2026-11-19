// Replaces util/io/log.cpp (which prints through Godot's OS/print_string) with stderr output.
#include "../../util/io/log.h"
#include "../../util/string/std_string.h"
#include <cstdio>

namespace zylann {
bool is_verbose_output_enabled() { return false; }
void print_line(const char *cstr) { std::fprintf(stderr, "%s\n", cstr); }
void print_line(const FwdConstStdString &s) { std::fprintf(stderr, "%s\n", s.s.c_str()); }
void print_warning(const char *w, const char *func, const char *file, int line) {
	std::fprintf(stderr, "WARNING: %s (%s %s:%d)\n", w, func, file, line);
}
void print_warning(const FwdConstStdString &w, const char *func, const char *file, int line) {
	print_warning(w.s.c_str(), func, file, line);
}
void print_error(FwdConstStdString e, const char *func, const char *file, int line) {
	std::fprintf(stderr, "ERROR: %s (%s %s:%d)\n", e.s.c_str(), func, file, line);
}
void print_error(const char *e, const char *func, const char *file, int line) {
	std::fprintf(stderr, "ERROR: %s (%s %s:%d)\n", e, func, file, line);
}
void print_error(const char *e, const char *msg, const char *func, const char *file, int line) {
	std::fprintf(stderr, "ERROR: %s %s (%s %s:%d)\n", e, msg, func, file, line);
}
void print_error(const char *e, const FwdConstStdString &msg, const char *func, const char *file, int line) {
	print_error(e, msg.s.c_str(), func, file, line);
}
void flush_stdout() { std::fflush(stdout); }
void open_log_file() {}
void close_log_file() {}
void flush_log_file() {}
} // namespace zylann
