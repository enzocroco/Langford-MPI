# Langford-MPI — Problème de Langford et calcul haute performance

Projet du module **CHPS-701**. Il compte les suites de Langford L(2, n) avec
plusieurs algorithmes séquentiels, puis les parallélise avec OpenMP, MPI et
une approche hybride MPI + OpenMP. Les performances sont mesurées sur le
supercalculateur ROMEO (Université de Reims Champagne-Ardenne).

Une suite de Langford d'ordre n contient deux fois chaque entier de 1 à n, et
les deux occurrences de k sont séparées par exactement k éléments.
Exemple pour n = 3 : `2 3 1 2 1 3`. Ces suites existent seulement si
n ≡ 0 ou 3 (mod 4). Leur nombre (une suite et son miroir comptent pour un)
est la suite OEIS [A014552](https://oeis.org/A014552).

## Contenu

| Chemin | Rôle |
|---|---|
| `include/langford/` | en-têtes : noyau de backtracking, méthode de Godfrey, outils de mesure |
| `src/core/` | solveurs séquentiels v0 à v4, Godfrey, découpage en tâches |
| `src/sequential/`, `src/openmp/`, `src/mpi/`, `src/hybrid/` | exécutables `langford_seq`, `langford_omp`, `langford_mpi`, `langford_hybrid` |
| `tests/` | tests automatisés (CTest) |
| `scripts/benchmarks/` | campagnes de mesure (ROMEO ou poste local) |
| `scripts/slurm/` | environnement ROMEO, compilation, jobs SLURM, soumission |
| `scripts/plots/` | agrégation des CSV et génération des figures |
| `results/raw/` | mesures brutes (un CSV et un fichier `.meta` par campagne) |
| `results/processed/` | mesures agrégées (médiane, quartiles, coefficient de variation) |
| `figures/<machine>/` | figures PDF vectorielles |
| `docs/` | rapport, guide de compréhension, présentation, préparation de l'oral |

## Algorithmes

| Nom | Principe |
|---|---|
| `v0` | backtracking naïf : valeurs 1..n placées dans l'ordre, tableau de cases |
| `v1` | valeurs placées de n à 1 (les plus contraintes d'abord) |
| `v2` | + symétrie miroir cassée sur la valeur n (moitié de l'arbre) |
| `v3` | + plateau stocké dans un masque 64 bits, candidats calculés par opérations bit à bit |
| `v4` | backtracking « par position » (case libre la plus à gauche) — conservé car **plus lent** que v3 |
| `godfrey_ref` | méthode algébrique de Godfrey, O(n·4ⁿ), produits en 128 bits |
| `godfrey` | même méthode, produits groupés en 64 bits sans branchement |

Les versions parallèles utilisent `v3` (backtracking, charge irrégulière) et
`godfrey` (charge parfaitement régulière).

## Compilation et tests

Prérequis : CMake ≥ 3.20, un compilateur C++20 avec OpenMP, une
implémentation MPI (Open MPI ≥ 4).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
cd build && ctest --output-on-failure
```

Sur macOS, le clang d'Apple ne fournit pas OpenMP ; utiliser le clang de
Homebrew (`brew install llvm libomp open-mpi`) :

```bash
cmake -S . -B build -DCMAKE_CXX_COMPILER=$(brew --prefix llvm)/bin/clang++ \
      -DCMAKE_AR=/usr/bin/ar -DCMAKE_RANLIB=/usr/bin/ranlib
```

Options CMake : `LANGFORD_OPENMP`, `LANGFORD_MPI` (ON par défaut),
`LANGFORD_NATIVE` (`-march=native`, ON), `LANGFORD_SANITIZE` (ASan + UBSan).

Les tests vérifient les comptes de trois façons indépendantes : énumération
explicite et validation de chaque suite pour les petits n, comparaison aux
valeurs publiées (OEIS A014552), accord entre le backtracking et la méthode
algébrique, qui ne partagent aucun code. Chaque stratégie parallèle est testée
avec plusieurs nombres de threads et de processus.

## Utilisation

Chaque exécution affiche une ligne CSV (colonne `valid` = 1 si le compte est
égal à la valeur publiée).

```bash
build/langford_seq    --n 15 --algo v3 --reps 5
build/langford_omp    --n 15 --algo v3 --strategy dynamic --depth 5 --threads 8
build/langford_omp    --n 16 --algo godfrey --strategy static
mpirun -np 8 build/langford_mpi    --n 15 --algo v3 --strategy rma --depth 5 --chunk 1
mpirun -np 2 build/langford_hybrid --n 15 --algo v3 --strategy rma --threads 4
```

Stratégies : OpenMP `static | cyclic | dynamic | guided | tasks` ;
MPI `block | cyclic | master | rma` ; hybride `static | rma`.
`--header` affiche l'en-tête CSV, `--stats` compte les nœuds visités
(séquentiel), `--weak W` (MPI, Godfrey) fixe W pas de Gray par processus.

## Reproduire les mesures sur ROMEO

Environnement vérifié dans la documentation officielle de ROMEO 2025 : nœuds
`x64cpu` (2 × AMD EPYC 9654, 192 cœurs), logiciels via Spack
(`romeo_load_x64cpu_env`), GCC 11.4.1, Open MPI 4.1.7, options SLURM
obligatoires `--account`, `--time`, `--mem`, `--constraint`.

```bash
ssh <login>@romeo1.univ-reims.fr
git clone https://github.com/enzocroco/Langford-MPI.git && cd Langford-MPI
ROMEO_ACCOUNT=<identifiant_projet> scripts/slurm/submit_all.sh   # + --with-showcase pour L(2,23), L(2,24)
squeue -u $USER                                                  # suivi des jobs
```

Les jobs écrivent les CSV dans `results/raw/` et les journaux dans
`results/logs/`. Ensuite, sur un poste avec Python 3 (pandas, matplotlib) :

```bash
scp '<login>@romeo1.univ-reims.fr:Langford-MPI/results/raw/*' results/raw/
python3 scripts/plots/process.py
python3 scripts/plots/plots.py --machine romeo
```

## Mesures sur un poste local

`scripts/benchmarks/run_local.sh` exécute des campagnes réduites. Les
fichiers sont étiquetés `local-<os>-<arch>` et ne doivent pas être présentés
comme des mesures ROMEO. Sur un processeur à cœurs hétérogènes (Apple
Silicon : cœurs performance et efficacité), le speedup local n'est
qu'indicatif.

```bash
BIN_DIR=$PWD/build scripts/benchmarks/run_local.sh
python3 scripts/plots/process.py
python3 scripts/plots/plots.py --machine local-darwin-arm64
```

## Documents

Les sources LaTeX sont dans `docs/` ; la charte commune est
`docs/common/chps701.sty`, la bibliographie `docs/common/references.bib`.

```bash
cd docs/rapport && latexmk -pdf rapport_CHPS701.tex
```

## Utilisation de l'intelligence artificielle

Un assistant d'IA a servi de support pour comprendre les technologies
(OpenMP, MPI, SLURM), les formules mathématiques et leur application. Les
choix techniques, les mesures et leur interprétation sont vérifiés et
assumés par l'auteur.
