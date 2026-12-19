#!/usr/bin/env bash
#SBATCH --job-name=langford-build
#SBATCH --constraint=x64cpu
#SBATCH --partition=instant
#SBATCH --nodes=1
#SBATCH --ntasks=4
#SBATCH --cpus-per-task=4
#SBATCH --mem=8G
#SBATCH --time=00:30:00
#SBATCH --output=results/logs/%x_%j.out
# --account is given on the command line (see submit_all.sh).
# 4 tasks: the MPI tests start up to 4 ranks with mpirun inside the allocation.
set -euo pipefail
cd "$SLURM_SUBMIT_DIR"
scripts/slurm/build_romeo.sh
