#!/usr/bin/env bash
#SBATCH --job-name=langford-mpi
#SBATCH --constraint=x64cpu
#SBATCH --partition=short
#SBATCH --ntasks-per-node=192
#SBATCH --exclusive
#SBATCH --mem=32G
#SBATCH --time=03:00:00
#SBATCH --output=results/logs/%x_%j.out
# Submit once per node count: sbatch --nodes=N 04_mpi.slurm (see submit_all.sh).
set -euo pipefail
cd "$SLURM_SUBMIT_DIR"
source scripts/slurm/env_romeo.sh
export BIN_DIR="$PWD/build-romeo"
scripts/benchmarks/campaign_mpi.sh
