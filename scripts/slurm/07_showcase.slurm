#!/usr/bin/env bash
#SBATCH --job-name=langford-showcase
#SBATCH --constraint=x64cpu
#SBATCH --partition=short
#SBATCH --nodes=8
#SBATCH --ntasks-per-node=2
#SBATCH --cpus-per-task=96
#SBATCH --exclusive
#SBATCH --mem=32G
#SBATCH --time=02:00:00
#SBATCH --output=results/logs/%x_%j.out
# L(2,23) and L(2,24) with Godfrey's method, one rank per socket.
set -euo pipefail
cd "$SLURM_SUBMIT_DIR"
source scripts/slurm/env_romeo.sh
export BIN_DIR="$PWD/build-romeo"
scripts/benchmarks/campaign_showcase.sh
