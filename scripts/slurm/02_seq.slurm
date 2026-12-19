#!/usr/bin/env bash
#SBATCH --job-name=langford-seq
#SBATCH --constraint=x64cpu
#SBATCH --partition=short
#SBATCH --nodes=1
#SBATCH --exclusive
#SBATCH --mem=16G
#SBATCH --time=04:00:00
#SBATCH --output=results/logs/%x_%j.out
# Whole node reserved: no other job disturbs the single-core timings.
set -euo pipefail
cd "$SLURM_SUBMIT_DIR"
source scripts/slurm/env_romeo.sh
export BIN_DIR="$PWD/build-romeo" LAUNCHER=none
scripts/benchmarks/campaign_seq.sh
