# TSP Solver — 2-opt and Or-opt Local Search

[![C build and smoke tests](https://github.com/AmirrezaBah/tsp-solver/actions/workflows/ci.yml/badge.svg)](https://github.com/AmirrezaBah/tsp-solver/actions/workflows/ci.yml)

A modular C99 implementation of local-search heuristics for the symmetric Travelling Salesman Problem (TSP). The project provides a reusable static library (`libtsp.a`) and a command-line executable (`tsp`).

## Features

- First-improvement 2-opt and Or-opt (relocation of one to three consecutive cities, including reversed insertion).
- Euclidean, rounded Euclidean and Manhattan distances.
- Random, nearest-neighbour and user-supplied initial tours.
- Full neighbourhood enumeration, configurable search deadlines and explicit local-optimum/time-limit status.
- Array-based tours, on-demand distances, cursor-based 2-opt search and in-place segment operations; no quadratic distance matrix.
- Extensible C API with user-defined move callbacks.

## Build and run

Requires GCC, GNU Make and a POSIX environment (Linux or WSL).

```bash
make
./tsp examples/square.tsp rounded nn 2opt
./tsp examples/square.tsp euclidean random oropt 5
```

```text
./tsp <instance> <distance> <initial> <move> [time_limit]
```

| Argument | Options |
| --- | --- |
| Distance | `euclidean`, `rounded`, `manhattan` |
| Initial tour | `random`, `nn`, `file:<path>` |
| Move | `2opt`, `oropt` |
| Time limit | Positive seconds; default 60 |

A supplied tour file must contain each city number from 1 to n exactly once. The CLI reports initial/final lengths, accepted moves, search duration, tour and a machine-readable `RESULT` row. Random initialization uses a fixed seed.

## Benchmarking

The benchmark campaign evaluates the current solver implementation on 21 coordinate instances ranging from 48 to 85,900 cities, across three distance metrics, two initializers and two local-search methods (252 configurations). Subsequent deadline validation changes do not alter the local-search algorithms. A targeted rerun of 36 configurations on att48, berlin52 and pr76 reproduced every recorded initial length, final length, move count and termination status; see [benchmark verification](benchmarks/VERIFICATION.md). All campaign runs used finite search limits of 2,700 seconds for 2-opt and 3,600 seconds for Or-opt.

| Outcome | Configurations |
| --- | ---: |
| Local optimum | 248 (98.4%) |
| Time limit reached | 4 (1.6%) |
| Execution errors | 0 |
| Total | 252 |

The complete [benchmark results](benchmarks/results.csv) include initial and final tour lengths, accepted moves, search and wall-clock durations, improvement percentages and termination status.

To reproduce the campaign on Linux, install Bash, Python 3, GCC, GNU Make, `sha256sum` and `flock`, and obtain the original 21 `.tsp` files. The importer prepares `instances/` from a ZIP archive or directory, verifying SHA-256 checksums before accepting any inputs. The campaign driver independently verifies them again. Obtain the instances from the [TSPLIB collection](https://comopt.ifi.uni-heidelberg.de/software/TSPLIB95/) or the original authorized course distribution; the original byte representation is required.

```bash
python3 benchmarks/import_instances.py /path/to/authorized-instance-archive.zip
bash run_tsp_campaign.sh
# Optional: run a small subset of the campaign
bash run_tsp_campaign.sh --max-runs 12
```

Benchmark timings are hardware-dependent. The complete campaign is separate from the fast automated tests.

The `rounded` metric applies nearest-integer Euclidean distance; it does not automatically implement every TSPLIB edge-weight convention. A local optimum is not a guarantee of global optimality. A time-limited run does not certify local optimality.

## Architecture

| Path | Purpose |
| --- | --- |
| `src/` | Instance parsing, distances, initialization, local moves, solver and CLI |
| `include/` | Public C API and internal tour helpers |
| `examples/` | Small self-contained example |
| `run_tsp_campaign.sh` | Reproducible campaign driver with resume support |
| `benchmarks/` | Experimental results (252 configurations) |
| `tests/` | Automated smoke tests |
| `IMPLEMENTATION.md` | Detailed implementation and library documentation |

Include `tsp.h` and link against `libtsp.a` and `libm` to use the solver in another C application. See the [implementation guide](IMPLEMENTATION.md) for the API, data structures and neighbourhood-search details.

## Testing

```bash
make
bash tests/smoke.sh
```

The smoke suite checks all 12 combinations of the three metrics, two automatic initializers and two move types on a synthetic instance, plus rejection of an invalid metric and invalid time limits at both CLI and library level. GitHub Actions builds with warnings treated as errors and runs the same suite on Ubuntu.

## License

The original solver software is provided under the [MIT License](LICENSE). Third-party TSPLIB instance files are not included or relicensed.

## Author and context

Personal portfolio repository maintained by Amirreza Bahmani. The solver was developed for the L2 Computer Science C programming project at Université de Picardie Jules Verne (2026–2027), developed in the context of a paired academic project. This repository is separate from the joint submission and does not redistribute the assignment handout or joint report.
