#!/usr/bin/env bash
# Reduced campaigns for a workstation (validation of the whole chain and
# indicative measurements). Results are labelled with the host name and must
# not be presented as ROMEO measurements.
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
CORES="${CORES:-$(getconf _NPROCESSORS_ONLN)}"
export REPS="${REPS:-5}" LAUNCHER=mpirun

SMALL_N="7 8 11 12" LARGE_N="7 8 11 12 15" REF_N="16" "$DIR/campaign_seq.sh"

threads="1 2 4"; t=8; while [[ "$t" -le "$CORES" ]]; do threads+=" $t"; t=$((t * 2)); done
[[ " $threads " == *" $CORES "* ]] || threads+=" $CORES"
THREADS="$threads" MAXT="$CORES" STRAT_THREADS="$((CORES / 2)) $CORES" BIND_THREADS="$((CORES / 2)) $CORES" N_BT=15 N_GF=16 DEPTH=5 "$DIR/campaign_omp.sh"

for p in 1 2 4 "$CORES"; do
  NODES=1 RPN="$p" N_BT=15 N_GF=16 DEPTH=5 REPS_BT=3 "$DIR/campaign_mpi.sh"
done
NODES=1 SPLITS="1x$CORES 2x$((CORES / 2)) $((CORES / 2))x2 ${CORES}x1" N_BT=15 N_GF=16 DEPTH=5 REPS_BT=3 \
  "$DIR/campaign_hybrid.sh"
RPN="$CORES" MAX_NODES=1 W=33554432 N=16 "$DIR/campaign_weak.sh"
