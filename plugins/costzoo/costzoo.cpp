// costzoo: FTLC provider plugin. __import("x.cost") compiles a "Cost Zoo" table into a checked constexpr database.
//
// One entry per line:
//   <algorithm> metric=<m> proof=<exact|tight|gap|upper_only> upper=<class> [lower=<class>] [exact="n-1"] [note="..."]
// Classes (ascending): 1 logn log2n n nlogn nlog2n n2 n2logn n3 exp
//
// What the proof levels mean (and what the plugin enforces at build time):
//   exact       exact count known: needs exact="formula"; lower == upper
//   tight       matching bounds, Theta(f): lower == upper
//   gap         both bounds known but they differ: lower < upper (strictly)
//   upper_only  only an upper bound is recorded: no lower=
// It also rejects lower > upper, unknown keys/classes, duplicate (algorithm, metric) pairs.
// The plugin checks the table is CONSISTENT. Whether each bound is TRUE is your (or your proof assistant's) job.
#include "plugin/plugin.h"

#include <cctype>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Ftl::Plugins::CostZoo {
using namespace Ftl::Plugin;

struct Cls { const char* token; const char* enumerator; const char* display; };
static const Cls kClasses[] = {
    {"1", "O1", "O(1)"},           {"logn", "Log", "O(log n)"},       {"log2n", "Log2", "O(log^2 n)"},
    {"n", "N", "O(n)"},            {"nlogn", "NLogN", "O(n log n)"},  {"nlog2n", "NLog2N", "O(n log^2 n)"},
    {"n2", "N2", "O(n^2)"},        {"n2logn", "N2Log", "O(n^2 log n)"}, {"n3", "N3", "O(n^3)"},
    {"exp", "Exp", "O(2^n)"},
};
static constexpr int kNumClasses = sizeof(kClasses) / sizeof(kClasses[0]);

static int class_rank(const std::string& t) {
    for (int i = 0; i < kNumClasses; ++i) if (t == kClasses[i].token) return i;
    return -1;
}

static bool name_ok(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s)
        if (!(std::isalnum(c) || c == '_' || c == ':' || c == '.' || c == '/' || c == '+' || c == '<' || c == '>' || c == '-'))
            return false;
    return true;
}
static bool metric_ok(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s) if (!(std::isalnum(c) || c == '_')) return false;
    return true;
}
static bool text_ok(const std::string& s) {  // printable ASCII, no quote/backslash
    for (unsigned char c : s) if (c < 0x20 || c > 0x7e || c == '"' || c == '\\') return false;
    return true;
}

// Split a line into whitespace-separated tokens; quotes group; '#' outside quotes starts a comment.
static bool tokenize(const std::string& line, std::vector<std::string>& toks) {
    std::string cur;
    bool inq = false;
    for (char c : line) {
        if (inq) { cur += c; if (c == '"') inq = false; continue; }
        if (c == '#') break;
        if (c == '"') { inq = true; cur += c; continue; }
        if (std::isspace(static_cast<unsigned char>(c))) { if (!cur.empty()) { toks.push_back(cur); cur.clear(); } continue; }
        cur += c;
    }
    if (inq) return false;
    if (!cur.empty()) toks.push_back(cur);
    return true;
}

struct Row {
    std::string name, metric, exact, note;
    int lower = -1, upper = -1;
    std::string proof;
};

static void provide(const FileIn& in, Out& out) {
    const std::string text(in.bytes.data(), in.bytes.size());
    auto fail = [&](size_t pos, const std::string& msg) { in.error(static_cast<unsigned>(pos), ("costzoo: " + msg).c_str()); };

    std::vector<Row> rows;
    std::set<std::pair<std::string, std::string>> seen;

    size_t off = 0;
    while (off <= text.size()) {
        size_t nl = text.find('\n', off);
        const size_t start = off;
        std::string line = text.substr(off, nl == std::string::npos ? std::string::npos : nl - off);
        off = (nl == std::string::npos) ? text.size() + 1 : nl + 1;

        std::vector<std::string> toks;
        if (!tokenize(line, toks)) { fail(start, "unterminated quote"); return; }
        if (toks.empty()) continue;

        Row r;
        r.name = toks[0];
        if (!name_ok(r.name)) { fail(start, "algorithm name '" + r.name + "' has unsupported characters (use letters, digits, _ : . / + < > -)"); return; }

        bool have_lower = false, have_upper = false, have_metric = false, have_proof = false, have_exact = false;
        std::set<std::string> keys;
        for (size_t i = 1; i < toks.size(); ++i) {
            size_t eq = toks[i].find('=');
            if (eq == std::string::npos || eq == 0) { fail(start, "expected key=value, got '" + toks[i] + "'"); return; }
            std::string key = toks[i].substr(0, eq), val = toks[i].substr(eq + 1);
            if (!keys.insert(key).second) { fail(start, "duplicate key '" + key + "'"); return; }
            const bool quoted = val.size() >= 2 && val.front() == '"' && val.back() == '"';
            if (quoted) val = val.substr(1, val.size() - 2);
            if (key == "exact" || key == "note") {
                if (!quoted) { fail(start, "'" + key + "' must be quoted, e.g. " + key + "=\"...\""); return; }
                if (!text_ok(val)) { fail(start, "'" + key + "' must be printable ASCII without quotes or backslashes"); return; }
                if (key == "exact") { r.exact = val; have_exact = true; } else r.note = val;
                continue;
            }
            if (quoted) { fail(start, "'" + key + "' must not be quoted"); return; }
            if (key == "metric") {
                if (!metric_ok(val)) { fail(start, "metric must be letters, digits or _"); return; }
                r.metric = val; have_metric = true;
            } else if (key == "proof") {
                if (val != "exact" && val != "tight" && val != "gap" && val != "upper_only") {
                    fail(start, "proof must be exact, tight, gap or upper_only"); return;
                }
                r.proof = val; have_proof = true;
            } else if (key == "lower" || key == "upper") {
                int rk = class_rank(val);
                if (rk < 0) { fail(start, "unknown complexity class '" + val + "' (use: 1 logn log2n n nlogn nlog2n n2 n2logn n3 exp)"); return; }
                if (key == "lower") { r.lower = rk; have_lower = true; } else { r.upper = rk; have_upper = true; }
            } else {
                fail(start, "unknown key '" + key + "'"); return;
            }
        }
        if (!have_metric) { fail(start, "missing metric="); return; }
        if (!have_proof)  { fail(start, "missing proof="); return; }
        if (!have_upper)  { fail(start, "missing upper="); return; }
        if (!seen.insert({r.name, r.metric}).second) { fail(start, "duplicate entry for " + r.name + " / " + r.metric); return; }

        if (have_lower && r.lower > r.upper) { fail(start, "lower bound exceeds upper bound"); return; }
        if (r.proof == "upper_only") {
            if (have_lower) { fail(start, "proof=upper_only must not give lower= (use proof=gap if both bounds are known)"); return; }
            if (have_exact) { fail(start, "proof=upper_only must not give exact="); return; }
        } else {
            if (!have_lower) { fail(start, "proof=" + r.proof + " needs lower="); return; }
            if (r.proof == "gap") {
                if (r.lower == r.upper) { fail(start, "proof=gap but lower == upper (that is proof=tight)"); return; }
                if (have_exact) { fail(start, "proof=gap must not give exact="); return; }
            } else {
                if (r.lower != r.upper) { fail(start, "proof=" + r.proof + " requires lower == upper"); return; }
                if (r.proof == "exact" && (!have_exact || r.exact.empty())) { fail(start, "proof=exact needs exact=\"formula\""); return; }
                if (r.proof == "tight" && have_exact) { fail(start, "proof=tight must not give exact= (use proof=exact)"); return; }
            }
        }
        rows.push_back(std::move(r));
    }

    auto q = [](const std::string& s) { return "\"" + s + "\""; };
    std::string c =
        "namespace costzoo {\n"
        "enum class Class : unsigned char { O1, Log, Log2, N, NLogN, NLog2N, N2, N2Log, N3, Exp, None };\n"
        "enum class Proof : unsigned char { Exact, Tight, Gap, UpperOnly };\n"
        "struct Entry { const char* name; const char* metric; Class lower; Class upper; Proof proof; const char* exact; const char* note; };\n";
    if (rows.empty()) {
        c += "inline constexpr Entry entries[1] = {};\n";
    } else {
        c += "inline constexpr Entry entries[] = {\n";
        for (const Row& r : rows) {
            std::string proof = r.proof == "exact" ? "Exact" : r.proof == "tight" ? "Tight" : r.proof == "gap" ? "Gap" : "UpperOnly";
            c += "  {" + q(r.name) + ", " + q(r.metric) + ", Class::" +
                 (r.lower >= 0 ? kClasses[r.lower].enumerator : "None") + ", Class::" + kClasses[r.upper].enumerator +
                 ", Proof::" + proof + ", " + q(r.exact) + ", " + q(r.note) + "},\n";
        }
        c += "};\n";
    }
    c += "inline constexpr unsigned long long count = " + std::to_string(rows.size()) + "ULL;\n";
    c +=
        "constexpr bool streq(const char* a, const char* b) { while (*a && *a == *b) { ++a; ++b; } return *a == *b; }\n"
        "// Index of the entry for `name` (and `metric`, if given), or -1.\n"
        "constexpr long long find(const char* name, const char* metric = nullptr) {\n"
        "  for (unsigned long long i = 0; i < count; ++i)\n"
        "    if (streq(entries[i].name, name) && (!metric || streq(entries[i].metric, metric))) return static_cast<long long>(i);\n"
        "  return -1;\n}\n"
        "constexpr unsigned long long count_proof(Proof p) {\n"
        "  unsigned long long n = 0;\n  for (unsigned long long i = 0; i < count; ++i) if (entries[i].proof == p) ++n;\n  return n;\n}\n"
        "// True when matching lower and upper bounds are NOT both recorded.\n"
        "constexpr bool has_gap(const Entry& e) { return e.proof == Proof::Gap || e.proof == Proof::UpperOnly; }\n"
        "constexpr const char* class_name(Class c) {\n  switch (c) {\n";
    for (int i = 0; i < kNumClasses; ++i)
        c += std::string("    case Class::") + kClasses[i].enumerator + ": return \"" + kClasses[i].display + "\";\n";
    c += "    case Class::None: return \"none recorded\";\n  }\n  return \"?\";\n}\n"
         "constexpr const char* proof_name(Proof p) {\n"
         "  switch (p) { case Proof::Exact: return \"exact\"; case Proof::Tight: return \"tight\"; case Proof::Gap: return \"gap\"; case Proof::UpperOnly: return \"upper only\"; }\n"
         "  return \"?\";\n}\n}\n";
    out.declare(c);
}

}  // namespace Ftl::Plugins::CostZoo

FTLC_PLUGIN({
    .name = "costzoo",
    .providers = {".cost"},
    .provide = Ftl::Plugins::CostZoo::provide,
});
