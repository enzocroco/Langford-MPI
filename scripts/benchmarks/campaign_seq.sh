#!/usr/bin/env bash
# Sequential campaign: contribution of every optimisation (time and visited
# nodes) and growth of the cost with n. Also measures the sequential
# references used for the parallel speedups.
source "$(dirname "$0")/lib.sh"
bench_init seq

SMALL_N="${SMALL_N:-7 8 11 12}"        # naive versions v0-v2
LARGE_N="${LARGE_N:-7 8 11 12 15 16}"  # v3, v4, Godfrey
REF_N="${REF_N:-19}"                   # long sequential reference (Godfrey), 1 run

for n in $SMALL_N; do
  for algo in v0 v1 v2; do run_seq --n "$n" --algo "$algo"; done
done
for n in $LARGE_N; do
  for algo in v3 v4 godfrey_ref godfrey; do run_seq --n "$n" --algo "$algo"; done
done
# Visited nodes (separate runs: counting nodes slows the kernel down).
for n in $SMALL_N; do
  for algo in v0 v1 v2 v3 v4; do REPS=1 run_seq --n "$n" --algo "$algo" --stats; done
done
for n in $REF_N; do REPS=1 run_seq --n "$n" --algo godfrey; done
