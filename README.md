# costzoo - FTLC provider plugin: a checked "Cost Zoo" of algorithm complexities

Which algorithms do we have **exact** proofs for, and which only have asymptotic or mismatched bounds?
`__import("stl.cost");` compiles a table of that knowledge into a `constexpr` database and **fails the build** if the table
contradicts itself.

```
std::max_element  metric=comparisons proof=exact lower=n upper=n exact="n-1"
std::sort         metric=comparisons proof=tight lower=nlogn upper=nlogn
std::partial_sort metric=comparisons proof=upper_only upper=nlogn note="no lower bound recorded"
```

## Proof ladder (enforced)
| `proof=` | meaning | build-time rule |
|---|---|---|
| `exact` | exact count known | needs `exact="formula"`; `lower == upper` |
| `tight` | matching bounds, Theta(f) | `lower == upper` |
| `gap` | both bounds known, they differ | `lower < upper` strictly |
| `upper_only` | only an upper bound recorded | no `lower=` |

Also rejected: `lower > upper`, unknown keys or classes, duplicate `(algorithm, metric)` pairs, unterminated quotes, non-ASCII notes.
Classes, ascending: `1 logn log2n n nlogn nlog2n n2 n2logn n3 exp`.

## Generated API (`namespace costzoo`)
`entries[]` (`name, metric, lower, upper, proof, exact, note`), `count`, `find(name, metric = nullptr)` (index or -1),
`count_proof(Proof)`, `has_gap(entry)`, `class_name(Class)`, `proof_name(Proof)`. All `constexpr`, so CI can
`static_assert` things like "no algorithm in this table silently loses its lower bound".

## Important
`examples/stl.cost` is **illustrative**. The plugin checks consistency, not truth: it cannot tell you that a bound is
correct. Verify each row (or tie rows to your Lean proofs) before relying on it.

## Build
    cp -r plugins/costzoo /path/to/ftlc/plugins/
    echo '#include "costzoo/costzoo.cpp"' >> /path/to/ftlc/plugins/ftlc_plugins.inc
    cd /path/to/ftlc && sh plugins/build.sh && ./ftlc-plugins --plugins     # expect: costzoo
    ./ftlc-plugins -o report examples/report.cpp && ./report

## Status
- `sh tests/run.sh` (g++ + a **stub** `plugin/plugin.h`): 25 checks pass (every error rule, error offsets, CRLF/comments,
  empty file, example compiles and prints the report).
- **Not run inside a real FTLC build.** Uses only `FTLC_PLUGIN({.name, .providers, .provide})`, `FileIn::bytes`,
  `FileIn::error(pos, msg)` and `Out::declare(code)` as seen in FTLC's public issue examples. If the real signatures differ,
  only `fail()` and the final `out.declare()` need adjusting.
