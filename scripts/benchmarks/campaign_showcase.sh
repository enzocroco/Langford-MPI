#!/usr/bin/env bash
# Large computation: L(2,23) and L(2,24) with the hybrid Godfrey solver on
# all allocated nodes, checked against the published values (OEIS A014552).
source "$(dirname "$0")/lib.sh"
NODES="${NODES:-${SLURM_JOB_NUM_NODES:-1}}"
RPN="${RPN:-2}"
TPR="${TPR:-96}"
ORDERS="${ORDERS:-23 24}"
bench_init "showcase_N${NODES}"
for n in $ORDERS; do REPS=1 run_hybrid "$NODES" "$RPN" "$TPR" --n "$n" --algo godfrey; done
