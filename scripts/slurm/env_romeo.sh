#!/usr/bin/env bash
# Software environment on ROMEO 2025, x86-64 CPU nodes (AMD EPYC 9654).
# Source: https://romeo.univ-reims.fr/documentation/ (pages "Charger ses
# logiciels" and "Utiliser OpenMPI"). ROMEO uses Spack instead of modules:
# nothing is available before romeo_load_x64cpu_env. Do not put these lines
# in ~/.bashrc (the documentation advises against it).
#
# Usage: source scripts/slurm/env_romeo.sh

romeo_load_x64cpu_env
# Open MPI built with GCC 11.4.1 (system compiler): one toolchain for the
# C++ code, OpenMP (libgomp) and MPI.
spack load openmpi@4.1.7 %gcc@11.4.1
# CMake >= 3.20 is required; load it from Spack if the system one is older.
if ! cmake --version 2>/dev/null | awk 'NR==1{split($3,v,"."); exit !(v[1]>3 || (v[1]==3 && v[2]>=20))}'; then
  spack load cmake
fi
export CXX=g++
echo "[env] $(g++ --version | head -1) | $(mpirun --version | head -1) | $(cmake --version | head -1)" >&2
