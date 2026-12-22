#!/usr/bin/env python3
"""Resolve the program counters recorded by sample_webprocess.sh to library + symbol.

Usage: resolve_samples.py <out dir> <staging lib dir> <nm binary> [thread name filter]
"""
import bisect
import collections
import os
import re
import subprocess
import sys

out_dir, staging, nm = sys.argv[1], sys.argv[2], sys.argv[3]
name_filter = sys.argv[4] if len(sys.argv) > 4 else ""

maps = []
for line in open(os.path.join(out_dir, "maps.txt")):
    parts = line.split()
    if len(parts) < 6:
        continue
    start, end = (int(x, 16) for x in parts[0].split("-"))
    maps.append((start, end, int(parts[2], 16), parts[5]))

symbol_cache = {}


def symbols_for(path):
    base = os.path.basename(path)
    if base in symbol_cache:
        return symbol_cache[base]
    table = []
    for root in (staging, os.path.join(staging, "gstreamer-1.0")):
        candidate = os.path.join(root, base)
        if os.path.exists(candidate):
            for flags in (["-n", "--defined-only"], ["-n", "-D", "--defined-only"]):
                text = subprocess.run([nm] + flags + [candidate], capture_output=True, text=True).stdout
                for row in text.splitlines():
                    cols = row.split()
                    if len(cols) == 3 and cols[1] in "tTwW":
                        table.append((int(cols[0], 16) & ~1, cols[2]))
            break
    table.sort()
    symbol_cache[base] = table
    return table


def resolve(address):
    for start, end, offset, path in maps:
        if start <= address < end:
            file_offset = address - start + offset
            table = symbols_for(path)
            name = "?"
            if table:
                index = bisect.bisect_right(table, (file_offset, "\xff")) - 1
                if index >= 0:
                    name = table[index][1]
            return os.path.basename(path), name
    return "?", "?"


counts = collections.Counter()
thread = None
for line in open(os.path.join(out_dir, "samples.txt")):
    header = re.match(r'Thread \d+ \(.*?LWP (\d+)[) ]+"([^"]*)"', line)
    if header:
        thread = header.group(2)
        continue
    reg = re.match(r"(pc|lr)\s+(0x[0-9a-f]+)", line)
    if reg and thread is not None and name_filter in thread:
        counts[(thread, reg.group(1)) + resolve(int(reg.group(2), 16))] += 1

for (thread, reg, lib, sym), n in sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])):
    print("%3d  %-16s %s  %-28s %s" % (n, thread, reg, lib, sym))
