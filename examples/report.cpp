__import("stl.cost");
using namespace costzoo;

static_assert(count == 6);
static_assert(count_proof(Proof::Exact) == 1 && count_proof(Proof::Tight) == 3);
static_assert(count_proof(Proof::Gap) == 1 && count_proof(Proof::UpperOnly) == 1);

constexpr auto sort_i = find("std::sort", "comparisons");
static_assert(sort_i >= 0 && entries[sort_i].lower == Class::NLogN && entries[sort_i].proof == Proof::Tight);
static_assert(find("std::sort", "swaps") == -1);          // nothing recorded for that metric
static_assert(!has_gap(entries[sort_i]));
static_assert(has_gap(entries[find("std::stable_sort/no_buf")]));

#include <cstdio>
int main() {
    std::printf("%-26s %-12s %-14s %-14s %s\n", "algorithm", "metric", "lower", "upper", "proof");
    for (unsigned long long i = 0; i < count; ++i) {
        const Entry& e = entries[i];
        std::printf("%-26s %-12s %-14s %-14s %s%s%s\n", e.name, e.metric, class_name(e.lower), class_name(e.upper),
                    proof_name(e.proof), e.exact[0] ? " = " : "", e.exact);
    }
    std::printf("\nwithout matching bounds: ");
    for (unsigned long long i = 0; i < count; ++i) if (has_gap(entries[i])) std::printf("%s ", entries[i].name);
    std::printf("\n");
}
