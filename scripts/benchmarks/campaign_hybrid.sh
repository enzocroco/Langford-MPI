#!/usr/bin/env bash
# Hybrid campaign for a given number of nodes: same cores, different splits
# between MPI ranks and OpenMP threads (ranks x threads = cores per node).
#   192 x 1  pure MPI          2 x 96  one rank per socket
#    24 x 8  one rank per CCD   1 x 192 one rank per node
source "$(dirname "$0")/lib.sh"
NODES="${NODES:-${SLURM_JOB_NUM_NODES:-1}}"
SPLITS="${SPLITS:-1x192 2x96 8x24 24x8}"
N_BT="${N_BT:-19}"
N_GF="${N_GF:-20}"
DEPTH="${DEPTH:-6}"
bench_init "hybrid_N${NODES}"

for split in $SPLITS; do
  rpn="${split%x*}"; t="${split#*x}"
  for s in static rma; do
    REPS="${REPS_BT:-3}" run_hybrid "$NODES" "$rpn" "$t" --n "$N_BT" --algo v3 --strategy "$s" --depth "$DEPTH" --chunk 4
  done
  run_hybrid "$NODES" "$rpn" "$t" --n "$N_GF" --algo godfrey
done
