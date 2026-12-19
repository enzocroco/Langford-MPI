cmake_minimum_required(VERSION 3.20)
project(langford_hpc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)  # unsigned __int128 for Godfrey's method
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(LANGFORD_NATIVE "Optimise for the build machine (-march=native)" ON)
option(LANGFORD_OPENMP "Build the OpenMP solver" ON)
option(LANGFORD_MPI "Build the MPI and hybrid solvers" ON)
option(LANGFORD_SANITIZE "Build with AddressSanitizer and UBSan (Debug)" OFF)

include(CheckCXXCompilerFlag)

add_library(langford_warnings INTERFACE)
target_compile_options(langford_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion
                                                   -Wno-sign-conversion)

add_library(langford_arch INTERFACE)
if(LANGFORD_NATIVE)
  check_cxx_compiler_flag(-march=native HAS_MARCH_NATIVE)
  check_cxx_compiler_flag(-mcpu=native HAS_MCPU_NATIVE)
  if(HAS_MARCH_NATIVE)
    target_compile_options(langford_arch INTERFACE -march=native)
  elseif(HAS_MCPU_NATIVE)
    target_compile_options(langford_arch INTERFACE -mcpu=native)
  endif()
endif()
if(LANGFORD_SANITIZE)
  target_compile_options(langford_arch INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(langford_arch INTERFACE -fsanitize=address,undefined)
endif()

# --- Core library: sequential solvers, task decomposition, Godfrey ---------
add_library(langford_core STATIC
  src/core/sequential.cpp
  src/core/godfrey.cpp
  src/core/tasks.cpp)
target_include_directories(langford_core PUBLIC include)
target_link_libraries(langford_core PUBLIC langford_arch PRIVATE langford_warnings)

add_executable(langford_seq src/sequential/main.cpp)
target_link_libraries(langford_seq PRIVATE langford_core langford_warnings)

# --- Tests ------------------------------------------------------------------
enable_testing()
add_executable(test_sequential tests/test_sequential.cpp)
target_link_libraries(test_sequential PRIVATE langford_core)
add_test(NAME sequential COMMAND test_sequential)
add_test(NAME seq_cli_v4 COMMAND langford_seq --n 12 --algo v4)
add_test(NAME seq_cli_godfrey COMMAND langford_seq --n 12 --algo godfrey)

# --- OpenMP -----------------------------------------------------------------
if(LANGFORD_OPENMP)
  find_package(OpenMP REQUIRED COMPONENTS CXX)
  add_library(langford_omp STATIC src/openmp/omp_solver.cpp)
  target_link_libraries(langford_omp PUBLIC langford_core OpenMP::OpenMP_CXX PRIVATE langford_warnings)
  target_compile_definitions(langford_omp PUBLIC LANGFORD_HAVE_OPENMP)

  add_executable(langford_omp_bin src/openmp/main.cpp)
  set_target_properties(langford_omp_bin PROPERTIES OUTPUT_NAME langford_omp)
  target_link_libraries(langford_omp_bin PRIVATE langford_omp langford_warnings)

  add_executable(test_openmp tests/test_openmp.cpp)
  target_link_libraries(test_openmp PRIVATE langford_omp)
  add_test(NAME openmp COMMAND test_openmp)
  set_tests_properties(openmp PROPERTIES ENVIRONMENT "OMP_NUM_THREADS=4")
endif()

# --- MPI and hybrid MPI + OpenMP -------------------------------------------
if(LANGFORD_MPI)
  find_package(MPI REQUIRED COMPONENTS CXX)
  add_executable(langford_mpi src/mpi/main.cpp)
  target_link_libraries(langford_mpi PRIVATE langford_core MPI::MPI_CXX langford_warnings)

  if(LANGFORD_OPENMP)
    add_executable(langford_hybrid src/hybrid/main.cpp)
    target_include_directories(langford_hybrid PRIVATE src/mpi)
    target_link_libraries(langford_hybrid PRIVATE langford_omp MPI::MPI_CXX langford_warnings)
  endif()

  # Each MPI test runs the solver on several orders; the driver exits with a
  # non-zero status if a count differs from the reference value.
  set(_mpi_run ${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG})
  foreach(np 1 3 4)
    foreach(strategy block cyclic rma)
      add_test(NAME mpi_${strategy}_np${np}
               COMMAND ${_mpi_run} ${np} ${MPIEXEC_PREFLAGS} $<TARGET_FILE:langford_mpi>
                       ${MPIEXEC_POSTFLAGS} --n 12 --algo v3 --strategy ${strategy} --depth 3 --chunk 2)
    endforeach()
    add_test(NAME mpi_godfrey_np${np}
             COMMAND ${_mpi_run} ${np} ${MPIEXEC_PREFLAGS} $<TARGET_FILE:langford_mpi>
                     ${MPIEXEC_POSTFLAGS} --n 12 --algo godfrey)
  endforeach()
  foreach(np 2 4)
    add_test(NAME mpi_master_np${np}
             COMMAND ${_mpi_run} ${np} ${MPIEXEC_PREFLAGS} $<TARGET_FILE:langford_mpi>
                     ${MPIEXEC_POSTFLAGS} --n 12 --algo v3 --strategy master --depth 3 --chunk 3)
  endforeach()
  if(LANGFORD_OPENMP)
    foreach(strategy static rma)
      add_test(NAME hybrid_${strategy}_np2
               COMMAND ${_mpi_run} 2 ${MPIEXEC_PREFLAGS} $<TARGET_FILE:langford_hybrid>
                       ${MPIEXEC_POSTFLAGS} --n 12 --algo v3 --strategy ${strategy} --threads 2 --depth 3)
    endforeach()
    add_test(NAME hybrid_godfrey_np2
             COMMAND ${_mpi_run} 2 ${MPIEXEC_PREFLAGS} $<TARGET_FILE:langford_hybrid>
                     ${MPIEXEC_POSTFLAGS} --n 12 --algo godfrey --threads 2)
  endif()
endif()
