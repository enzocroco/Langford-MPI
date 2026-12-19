#!/usr/bin/env bash
#SBATCH --job-name=langford-hybrid
#SBATCH --constraint=x64cpu
#SBATCH --partition=short
#SBATCH --exclusive
#SBATCH --mem=32G
#SBATCH --time=03:00:00
#SBATCH --output=results/logs/%x_%j.out
# Submit once per node count: sbatch --nodes=N 05_hybrid.slurm. The
# rank/thread split is chosen per run by srun inside the campaign.
set -euo pipefail
cd "$SLURM_SUBMIT_DIR"
source scripts/slurm/env_romeo.sh
export BIN_DIR="$PWD/build-romeo"
scripts/benchmarks/campaign_hybrid.sh
