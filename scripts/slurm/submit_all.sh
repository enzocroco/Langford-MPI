#!/usr/bin/env bash
# Submits the complete ROMEO campaign. The build job runs first; every
# benchmark job waits for it to succeed (afterok dependency).
#
# Usage (from the repository root, on a ROMEO login node):
#   ROMEO_ACCOUNT=<project id> scripts/slurm/submit_all.sh [--with-showcase]
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${ROMEO_ACCOUNT:?set ROMEO_ACCOUNT to your ROMEO project id}"
NODE_COUNTS="${NODE_COUNTS:-1 2 4 8}"
mkdir -p results/logs results/raw
S="sbatch --parsable --account=$ROMEO_ACCOUNT"

build=$($S scripts/slurm/01_build.slurm)
echo "build    $build"
dep="--dependency=afterok:$build"
echo "seq      $($S $dep scripts/slurm/02_seq.slurm)"
echo "omp      $($S $dep scripts/slurm/03_omp.slurm)"
for n in $NODE_COUNTS; do
  echo "mpi    N=$n $($S $dep --nodes="$n" scripts/slurm/04_mpi.slurm)"
  echo "hybrid N=$n $($S $dep --nodes="$n" scripts/slurm/05_hybrid.slurm)"
done
echo "weak     $($S $dep scripts/slurm/06_weak.slurm)"
if [[ "${1:-}" == "--with-showcase" ]]; then
  echo "showcase $($S $dep scripts/slurm/07_showcase.slurm)"
fi
echo "Follow with: squeue -u \$USER   |   logs in results/logs/, CSV in results/raw/"
