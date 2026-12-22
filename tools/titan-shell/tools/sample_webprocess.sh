#!/bin/sh
# Usage: sample_webprocess.sh <out dir> <samples>
# Attaches the debugger to the running WPEWebProcess on the TV a few times and records
# every thread's program counter and link register, plus the process memory map.
OUT=$1; N=${2:-8}; mkdir -p "$OUT"
ssh tv 'P=$(pidof WPEWebProcess | tr " " "\n" | head -1); cat /proc/$P/maps' > "$OUT/maps.txt"
ssh tv "R=/mtd_rwarea/apdat/titan-shell; P=\$(pidof WPEWebProcess | tr ' ' '\n' | head -1); i=0; while [ \$i -lt $N ]; do echo \"=== sample \$i\"; LD_LIBRARY_PATH=\$R/usr/lib \$R/debug/gdb -q -nx -batch -iex 'set auto-solib-add off' -iex 'set pagination off' -p \$P -ex 'thread apply all info registers pc lr r0 r1 r2 r3' 2>&1 | grep -E '^Thread|^pc|^lr|^r[0-3] |rror|denied'; i=\$((i+1)); done" > "$OUT/samples.txt" 2>&1
echo "maps lines=$(wc -l < "$OUT/maps.txt") sample lines=$(wc -l < "$OUT/samples.txt")"
