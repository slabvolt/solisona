#!/usr/bin/env bash
# Run every Solisona Rev A.1/A.2 Slabvolt proof-of-concept circuit and save the output under results/.
# Usage: SLABVOLT=/path/to/slabvolt SLABVOLT_PARTS=/path/to/slabvolt/parts ./run-all.sh
set -u
here="$(cd "$(dirname "$0")" && pwd)"
SV="${SLABVOLT:-slabvolt}"
PARTS="${SLABVOLT_PARTS:-parts}"
LOCAL="$here/parts"
out="$here/results"
mkdir -p "$out"
echo "Slabvolt: $("$SV" --version)"
{
  echo "# Slabvolt check + run of sim/slabvolt ($(date '+%Y-%m-%d %H:%M %Z'))"
  echo "Slabvolt: $("$SV" --version)"
} > "$out/summary.txt"
for f in "$here"/circuits/*.circuit.toml; do
  n="$(basename "$f" .circuit.toml)"
  "$SV" circuit check --parts "$PARTS" --parts "$LOCAL" "$f" > "$out/$n.check.txt" 2>&1
  chk=$?
  "$SV" circuit fmt --check --parts "$PARTS" --parts "$LOCAL" "$f" > /dev/null 2>&1
  fmt=$?
  "$SV" run "$f" --until 50ms --step 100us --parts "$PARTS" --parts "$LOCAL" > "$out/$n.csv" 2> "$out/$n.run.txt"
  run=$?
  last="$(tail -1 "$out/$n.csv")"
  echo "$n | check=$chk fmt_check=$fmt run=$run | last: $last" | tee -a "$out/summary.txt"
done
for f in "$here"/spice/*.cir; do
  n="$(basename "$f" .cir)"
  "$SV" run "$f" --out "$out/$n.csv" > "$out/$n.stdout.txt" 2> "$out/$n.run.txt"
  run=$?
  echo "$n | run=$run | $(grep -c . "$out/$n.stdout.txt") output lines" | tee -a "$out/summary.txt"
done
