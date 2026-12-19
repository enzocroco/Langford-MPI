#!/usr/bin/env bash
# Weak scaling of Godfrey's method: every rank sums exactly W Gray-code
# steps, whatever the number of ranks, so the ideal time is constant.
# (The backtracking work cannot be controlled this precisely: its tasks have
# unpredictable sizes, so weak scaling is not defined for it here.)
source "$(dirname "$0")/lib.sh"
MAX_NODES="${MAX_NODES:-${SLURM_JOB_NUM_NODES:-1}}"
RPN="${RPN:-192}"
W="${W:-268435456}"   # 2^28 steps per rank, a few seconds
N="${N:-20}"
bench_init weak

for p in 1 2 4 8 16 32 64 96 128 192; do
  if [[ "$p" -le "$RPN" ]]; then run_mpi 1 "$p" --n "$N" --algo godfrey --weak "$W"; fi
done
nodes=2
while [[ "$nodes" -le "$MAX_NODES" ]]; do
  run_mpi "$nodes" "$RPN" --n "$N" --algo godfrey --weak "$W"
  nodes=$((nodes * 2))
done
