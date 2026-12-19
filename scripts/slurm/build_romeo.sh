#!/usr/bin/env bash
# Configures, builds and tests the project on a ROMEO compute node.
# Building on the compute node lets -march=native target the EPYC 9654.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="${BUILD:-$ROOT/build-romeo}"
source "$ROOT/scripts/slurm/env_romeo.sh"
cmake -S "$ROOT" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ \
  -DMPIEXEC_EXECUTABLE="$(command -v mpirun)"
cmake --build "$BUILD" -j "${SLURM_CPUS_ON_NODE:-8}"
(cd "$BUILD" && OMP_NUM_THREADS=4 ctest --output-on-failure)
