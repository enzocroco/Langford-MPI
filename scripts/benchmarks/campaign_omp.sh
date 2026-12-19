#!/usr/bin/env bash
# OpenMP campaign on one node: strong scaling, scheduling strategies,
# task granularity (depth) and thread placement.
source "$(dirname "$0")/lib.sh"
bench_init omp

THREADS="${THREADS:-1 2 4 8 16 24 32 48 64 96 128 160 192}"
MAXT="${MAXT:-192}"
N_BT="${N_BT:-16}"   # backtracking order
N_GF="${N_GF:-19}"   # Godfrey order (long enough for 192 threads)
DEPTH="${DEPTH:-5}"
STRAT_THREADS="${STRAT_THREADS:-32 $MAXT}"
BIND_THREADS="${BIND_THREADS:-48 96}"

# 1. Strong scaling, best strategies.
for t in $THREADS; do
  run_omp "$t" --n "$N_BT" --algo v3 --strategy dynamic --depth "$DEPTH" --chunk 1
  run_omp "$t" --n "$N_BT" --algo godfrey --strategy static
done
for t in $THREADS; do
  if [[ "$t" -ge 8 ]]; then REPS=3 run_omp "$t" --n "$N_GF" --algo godfrey --strategy static; fi
done

# 2. Scheduling strategies at full and partial node.
for t in $STRAT_THREADS; do
  for s in static cyclic dynamic guided tasks; do
    run_omp "$t" --n "$N_BT" --algo v3 --strategy "$s" --depth "$DEPTH" --chunk 1
  done
  run_omp "$t" --n "$N_BT" --algo godfrey --strategy dynamic --ranges $((t * 16))
done

# 3. Granularity: number of tasks vs balance and overhead.
for d in 1 2 3 4 5 6 7; do
  for s in static dynamic; do
    REPS=3 run_omp "$MAXT" --n "$N_BT" --algo v3 --strategy "$s" --depth "$d" --chunk 1
  done
done

# 4. Thread placement (two sockets per node).
for bind in close spread; do
  for t in $BIND_THREADS; do
    OMP_PROC_BIND="$bind" REPS=3 run_omp "$t" --n "$N_BT" --algo v3 --strategy dynamic --depth "$DEPTH" \
      --tag "$bind"
  done
done
