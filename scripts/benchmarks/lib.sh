#!/usr/bin/env bash
# Helpers shared by the benchmark campaigns. A campaign sources this file,
# calls `bench_init <name>` and then the run_* functions; every run appends
# CSV lines to $OUT. Works under SLURM (srun) and on a workstation (mpirun).
#
# Environment:
#   BIN_DIR   directory with langford_seq/omp/mpi/hybrid (default: build)
#   RAW_DIR   output directory (default: results/raw)
#   MACHINE   label stored in file names (default: romeo on SLURM, else
#             local-<os>-<arch>; the host name is never recorded)
#   REPS      repetitions per configuration (default: 5)
#   LAUNCHER  srun | mpirun (default: srun if SLURM_JOB_ID is set)

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BIN_DIR="${BIN_DIR:-$ROOT/build}"
RAW_DIR="${RAW_DIR:-$ROOT/results/raw}"
REPS="${REPS:-5}"
if [[ -n "${SLURM_JOB_ID:-}" ]]; then
  LAUNCHER="${LAUNCHER:-srun}"
  MACHINE="${MACHINE:-romeo}"
else
  LAUNCHER="${LAUNCHER:-mpirun}"
  MACHINE="${MACHINE:-local-$(uname -s | tr '[:upper:]' '[:lower:]')-$(uname -m)}"
fi
export OMP_PLACES="${OMP_PLACES:-cores}"
export OMP_PROC_BIND="${OMP_PROC_BIND:-close}"

# bench_init <campaign>: creates $OUT with the CSV header and a metadata file.
bench_init() {
  local campaign="$1" stamp
  stamp="$(date +%Y%m%d-%H%M%S)"
  mkdir -p "$RAW_DIR"
  OUT="$RAW_DIR/${campaign}_${MACHINE}_${stamp}${SLURM_JOB_ID:+_$SLURM_JOB_ID}.csv"
  echo "machine,$("$BIN_DIR/langford_seq" --header --n 3 | head -1)" > "$OUT"
  {
    echo "campaign: $campaign"
    echo "machine: $MACHINE"
    echo "date: $(date -Iseconds 2>/dev/null || date)"
    echo "host: ${SLURM_JOB_NODELIST:-$MACHINE}"
    echo "git_commit: $(git -C "$ROOT" rev-parse HEAD 2>/dev/null || echo unknown)"
    echo "git_dirty: $(git -C "$ROOT" status --porcelain 2>/dev/null | wc -l | tr -d ' ')"
    echo "compiler: $(grep -E '^CMAKE_CXX_COMPILER:' "$BIN_DIR/CMakeCache.txt" 2>/dev/null | cut -d= -f2)"
    echo "compiler_version: $("$(grep -E '^CMAKE_CXX_COMPILER:' "$BIN_DIR/CMakeCache.txt" | cut -d= -f2)" --version 2>/dev/null | head -1)"
    echo "mpi: $(mpirun --version 2>/dev/null | head -1)"
    echo "reps: $REPS"
    echo "omp_places: $OMP_PLACES"
    echo "omp_proc_bind: $OMP_PROC_BIND"
    echo "slurm_job: ${SLURM_JOB_ID:-none} nodes=${SLURM_JOB_NODELIST:-none}"
    echo "--- cpu ---"
    (lscpu 2>/dev/null || sysctl -n machdep.cpu.brand_string hw.ncpu hw.perflevel0.physicalcpu hw.perflevel1.physicalcpu 2>/dev/null) | head -30
  } > "${OUT%.csv}.meta"
  echo "[bench] writing $OUT" >&2
}

# Prefixes every CSV line coming from a solver with the machine label.
_tag() { sed -n "/^[a-z]*,/s/^/${MACHINE},/p" >> "$OUT"; }

# run_seq <args...>
run_seq() {
  echo "[seq] $*" >&2
  "$BIN_DIR/langford_seq" --reps "$REPS" "$@" | _tag
}

# run_omp <threads> <args...>
run_omp() {
  local t="$1"; shift
  echo "[omp T=$t] $*" >&2
  if [[ "$LAUNCHER" == srun ]]; then
    OMP_NUM_THREADS="$t" srun --nodes=1 --ntasks=1 --cpus-per-task="$t" --cpu-bind=none \
      "$BIN_DIR/langford_omp" --reps "$REPS" --threads "$t" "$@" | _tag
  else
    OMP_NUM_THREADS="$t" "$BIN_DIR/langford_omp" --reps "$REPS" --threads "$t" "$@" | _tag
  fi
}

# run_mpi <nodes> <ranks_per_node> <args...>
run_mpi() {
  local nodes="$1" rpn="$2"; shift 2
  local np=$((nodes * rpn))
  echo "[mpi N=$nodes P=$np] $*" >&2
  if [[ "$LAUNCHER" == srun ]]; then
    srun --nodes="$nodes" --ntasks="$np" --ntasks-per-node="$rpn" --cpus-per-task=1 --cpu-bind=cores \
      "$BIN_DIR/langford_mpi" --reps "$REPS" "$@" | _tag
  else
    mpirun -np "$np" --oversubscribe "$BIN_DIR/langford_mpi" --reps "$REPS" "$@" 2>/dev/null | _tag
  fi
}

# run_hybrid <nodes> <ranks_per_node> <threads_per_rank> <args...>
run_hybrid() {
  local nodes="$1" rpn="$2" t="$3"; shift 3
  local np=$((nodes * rpn))
  echo "[hybrid N=$nodes P=$np T=$t] $*" >&2
  if [[ "$LAUNCHER" == srun ]]; then
    OMP_NUM_THREADS="$t" srun --nodes="$nodes" --ntasks="$np" --ntasks-per-node="$rpn" \
      --cpus-per-task="$t" --cpu-bind=cores \
      "$BIN_DIR/langford_hybrid" --reps "$REPS" --threads "$t" "$@" | _tag
  else
    OMP_NUM_THREADS="$t" mpirun -np "$np" --oversubscribe --bind-to none \
      "$BIN_DIR/langford_hybrid" --reps "$REPS" --threads "$t" "$@" 2>/dev/null | _tag
  fi
}
