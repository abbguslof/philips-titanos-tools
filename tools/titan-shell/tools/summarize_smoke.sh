#!/bin/sh
# Usage: summarize_smoke.sh <log file>  — prints the distinct EME/shim milestones of a harness run.
LOG=$1
grep -aE 'EME\] [0-9:]+ (access|message|licence|session.update|keystatuses|media|video: (encrypted|loadedmetadata|playing|error)|EME error|generateRequest)|\[wv\] version|wv-timer|Cdm::decrypt|malformed|dropped|terminated|permission-request\]|frames seen|\[ERROR' "$LOG" \
  | sed -e 's#^http://[^ ]* CONSOLE LOG ##' | cut -c1-150 \
  | awk '{k=$0; sub(/^\[EME\] [0-9:]+ /,"",k); c[k]++; if (c[k]==1) print}'
echo "last playback position: $(grep -aoE 't=[0-9.]+ frames=[0-9]+' "$LOG" | tail -1)   vendor decrypt traces: $(grep -ac 'input_data_length' "$LOG")"
