#!/bin/sh
# Host-side tests: g++ + a STUB plugin.h. Does not need FTLC.
set -e; cd "$(dirname "$0")"
g++ -std=c++20 -Wall -Wextra -Istub host_test.cpp -o /tmp/cz_host
t=$(mktemp -d)
ok() { echo "PASS $1"; }

# 1. example table compiles, static_asserts hold, report runs
/tmp/cz_host ../examples/stl.cost > $t/gen.h
{ echo '#include "gen.h"'; sed '1d' ../examples/report.cpp; } > $t/use.cpp
g++ -std=c++20 -Wall -I$t -o $t/use $t/use.cpp
res=$($t/use)
case "$res" in *"std::sort"*"O(n log n)"*"tight"*) ;; *) echo "FAIL report: $res"; exit 1;; esac
case "$res" in *"std::max_element"*"= n-1"*) ;; *) echo "FAIL exact formula: $res"; exit 1;; esac
case "$res" in *"without matching bounds: std::stable_sort/no_buf std::partial_sort"*) ok "example compiles, static_asserts hold, report correct";; *) echo "FAIL gap list: $res"; exit 1;; esac

# 2. every rule gives an error
check() { name=$1; want=$2; shift 2; printf "$@" > $t/bad.cost
  out=$(/tmp/cz_host $t/bad.cost || true)
  case "$out" in *"$want"*) ok "$name";; *) echo "FAIL $name: got: $out"; exit 1;; esac; }
check "missing metric"      "missing metric="      'a proof=tight lower=n upper=n\n'
check "missing proof"       "missing proof="       'a metric=m lower=n upper=n\n'
check "missing upper"       "missing upper="       'a metric=m proof=upper_only\n'
check "unknown key"         "unknown key 'foo'"    'a metric=m proof=tight lower=n upper=n foo=1\n'
check "unknown class"       "unknown complexity class" 'a metric=m proof=tight lower=n upper=n3x\n'
check "bad proof"           "proof must be"        'a metric=m proof=maybe lower=n upper=n\n'
check "not key=value"       "expected key=value"   'a metric=m proof=tight lower=n upper=n stray\n'
check "duplicate key"       "duplicate key"        'a metric=m metric=k proof=tight lower=n upper=n\n'
check "lower > upper"       "lower bound exceeds"  'a metric=m proof=gap lower=n2 upper=n\n'
check "tight but differ"    "requires lower == upper" 'a metric=m proof=tight lower=n upper=nlogn\n'
check "gap but equal"       "that is proof=tight"  'a metric=m proof=gap lower=n upper=n\n'
check "exact needs formula" "needs exact="         'a metric=m proof=exact lower=n upper=n\n'
check "exact but differ"    "requires lower == upper" 'a metric=m proof=exact lower=n upper=n2 exact="x"\n'
check "tight with exact"    "must not give exact=" 'a metric=m proof=tight lower=n upper=n exact="n"\n'
check "upper_only + lower"  "must not give lower=" 'a metric=m proof=upper_only lower=n upper=n\n'
check "needs lower"         "needs lower="         'a metric=m proof=tight upper=n\n'
check "duplicate pair"      "duplicate entry"      'a metric=m proof=tight lower=n upper=n\na metric=m proof=tight lower=n upper=n\n'
check "unterminated quote"  "unterminated quote"   'a metric=m proof=tight lower=n upper=n note="oops\n'
check "unquoted note"       "must be quoted"       'a metric=m proof=tight lower=n upper=n note=hi\n'
check "quote in value"      "must be printable ASCII" 'a metric=m proof=tight lower=n upper=n note="a\\\\b"\n'
check "bad name"            "unsupported characters" 'a$b metric=m proof=tight lower=n upper=n\n'

# 3. same name, different metrics is fine; comments/blank lines/CRLF; empty file
printf '# c\r\n\r\na metric=cmp proof=tight lower=n upper=n # trailing\r\na metric=swaps proof=upper_only upper=n2' > $t/ok2.cost
/tmp/cz_host $t/ok2.cost > $t/o2.h
printf '#include "o2.h"\nstatic_assert(costzoo::count==2&&costzoo::find("a","swaps")==1);int main(){}\n' > $t/o2.cpp
g++ -std=c++20 -I$t -fsyntax-only $t/o2.cpp; ok "same algorithm / two metrics, comments, CRLF, no trailing newline"
printf '' > $t/empty.cost; /tmp/cz_host $t/empty.cost > $t/e.h
printf '#include "e.h"\nstatic_assert(costzoo::count==0&&costzoo::find("x")==-1);int main(){}\n' > $t/e.cpp
g++ -std=c++20 -I$t -fsyntax-only $t/e.cpp; ok "empty file gives an empty, valid table"

# 4. error offset = byte offset of the offending line
printf 'a metric=m proof=tight lower=n upper=n\nb metric=m proof=tight lower=n upper=n2\n' > $t/off.cost
out=$(/tmp/cz_host $t/off.cost || true)
want=$(printf 'a metric=m proof=tight lower=n upper=n\n' | wc -c | tr -d ' ')
case "$out" in "ERROR@$want:"*) ok "error offset points at the offending line ($want)";; *) echo "FAIL offset: $out"; exit 1;; esac
echo "ALL PASSED"
