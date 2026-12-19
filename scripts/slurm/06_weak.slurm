#!/usr/bin/env bash
#SBATCH --job-name=langford-weak
#SBATCH --constraint=x64cpu
#SBATCH --partition=short
#SBATCH --nodes=8
#SBATCH --ntasks-per-node=192
#SBATCH --exclusive
#SBATCH --mem=32G
#SBATCH --time=01:00:00
#SBATCH --output=results/logs/%x_%j.out
# 8 nodes x 192 cores = 1536 cores, the default per-user limit on ROMEO.
set -euo pipefail
cd "$SLURM_SUBMIT_DIR"
source scripts/slurm/env_romeo.sh
export BIN_DIR="$PWD/build-romeo"
scripts/benchmarks/campaign_weak.sh
