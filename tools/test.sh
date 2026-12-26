#!/bin/sh
# Independent sections in parallel; the timing section runs alone so its numbers mean something.
cd "$(dirname "$0")/.."; rc=0; pids=""
for n in 1 2 3 4 6 7; do build/test_sim.exe $n > build/test_$n.log 2>&1 & pids="$pids $!"; done
for p in $pids; do wait $p || rc=1; done
build/test_sim.exe 5 > build/test_5.log 2>&1 || rc=1
cat build/test_[1-7].log; exit $rc
