#!/usr/bin/env bash
# Pure MPI campaign for a given number of nodes (one rank per core):
# distribution strategies for the irregular backtracking and strong scaling
# of both algorithms across nodes. Run it once per node count.
source "$(dirname "$0")/lib.sh"
NODES="${NODES:-${SLURM_JOB_NUM_NODES:-1}}"
RPN="${RPN:-192}"           # ranks per node (cores per node on ROMEO x64cpu)
N_BT="${N_BT:-19}"
N_GF="${N_GF:-20}"
DEPTH="${DEPTH:-6}"
bench_init "mpi_N${NODES}"

for s in block cyclic master rma; do
  if [[ "$s" == master && $((NODES * RPN)) -lt 2 ]]; then continue; fi  # needs a worker
  REPS="${REPS_BT:-3}" run_mpi "$NODES" "$RPN" --n "$N_BT" --algo v3 --strategy "$s" --depth "$DEPTH" --chunk 1
done
run_mpi "$NODES" "$RPN" --n "$N_GF" --algo godfrey
