// Host-test stub ONLY. Mirrors the calls used in costzoo.cpp; the real header may differ in detail.
#pragma once
#include <string>
#include <string_view>
#include <vector>
namespace Ftl::Plugin {
struct FileIn { std::string_view bytes; mutable std::string err; mutable long pos = -1;
  void error(unsigned p, const char* m) const { pos = p; err = m; } };
struct Out { std::string code; void declare(const std::string& s) { code += s; } };
struct Plugin { const char* name; std::vector<const char*> providers; void (*provide)(const FileIn&, Out&); };
}
#define FTLC_PLUGIN(...) static const Ftl::Plugin::Plugin g_plugin = __VA_ARGS__;
