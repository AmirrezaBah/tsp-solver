# TSP local-search solver (2-opt / Or-opt)

C implementation of a Travelling Salesman Problem local-search solver. It is
organised as a static library (`libtsp.a`) and a separate command-line
program (`tsp`) that uses the library.

## Requirements

- GCC and Make on Linux / Ubuntu
- A C99 compiler and `libm` (linked by the Makefile)

## Build

```bash
make clean
make
```

The build uses `-Wall -Wextra -std=c99 -O2` and produces no warnings. The
result is `tsp` and `libtsp.a`.

## Run

```bash
./tsp <instance> <distance> <initial> <move> [time_limit]
```

| Argument     | Values                                                       |
|--------------|--------------------------------------------------------------|
| `instance`   | path of a TSPLIB file with a `NODE_COORD_SECTION`            |
| `distance`   | `euclidean`, `rounded` (TSPLIB convention), `manhattan`      |
| `initial`    | `random`, `nn` (nearest neighbour), or `file:<path>`         |
| `move`       | `2opt`, `oropt`                                              |
| `time_limit` | optional, in seconds (default 60)                            |

Examples:

```bash
./tsp instances/berlin52.tsp rounded nn 2opt
./tsp instances/pcb1173.tsp euclidean random oropt 30
./tsp instances/berlin52.tsp rounded file:my_tour.txt 2opt
```

`file:<path>` lets the user supply their own initial tour: a text file with
the `n` city numbers (from 1 to `n`) separated by spaces or new lines. A
tour that is not a valid permutation is rejected with an error message.

The program prints the initial and final tour lengths, the number of moves,
the execution time, the final tour (starting from city 1) and a last line
beginning with `RESULT,` that can be copied into the table of results:

```
RESULT,<instance>,<distance>,<initial>,<move>,<initial length>,<final length>,<moves>,<time>,<status>
```

`<status>` is `local_optimum` or `time_limit`. Every error (unknown option,
missing file, malformed instance, invalid tour, ...) prints a message on
`stderr` and makes the program exit with status 1.

City numbers shown to the user start at 1; internally cities are numbered
from 0. The random generator uses a fixed seed (`RANDOM_SEED` in
`src/main.c`) so that experiments are reproducible.

## Stopping criteria

- **Local optimum**: no improving move exists in the whole neighbourhood.
- **Time limit**: the search stops when `time_limit` seconds have elapsed
  (measured from the start of the local search; building the initial tour is
  not counted). The solver then returns the best tour it has: the tour is
  only ever modified by improving moves, so the current tour is always the
  best one found so far and it is always a valid permutation.

## Search behaviour

- **2-opt** examines every pair of non-adjacent edges `(a,b)` and `(c,d)`
  and replaces them by `(a,c)` and `(b,d)`.
- **Or-opt** examines every segment of 1, 2 or 3 consecutive cities
  (including segments that wrap around the end of the array, since the tour
  is a cycle) and every other edge `(e,f)` of the tour, inserting the
  segment in its original direction and, for 2 or 3 cities, reversed.
- A move is applied only when its variation is strictly negative
  (`delta < 0`, computed in `long double`).
- **First improvement**: each call to a movement function applies the first
  improving move it finds. `improve_tour` calls it again until no improving
  move is found or the time limit is reached. A call that finds nothing has
  scanned the complete neighbourhood, so the final tour is a true local
  optimum.
- The tour is a cycle, so the city stored in `tour[0]` may change
  (Or-opt rotates the array to move segments that wrap around). The cycle is
  what matters; `main` prints it starting from city 1.

## Data structures and efficiency

- The tour is an array of `n` integers. Cities are stored as coordinates;
  no `n x n` distance matrix is built (it would not fit for the large
  instances), distances are computed when needed.
- 2-opt reverses the shorter of the two parts of the cycle (same result,
  at most `n/4` swaps (rounding down)).
- The 2-opt search keeps a *cursor* in `SearchControl`: after a move,
  the next search resumes at the same position, wrapping around if needed.
  Or-opt restarts at index zero after rotating the array. This changes only
  the search order, not the set of moves considered. No full-tour length
  is recomputed while searching.
- The distance used inside the search loops is `fast_distance()`, an
  inlined version of the three public distance functions (it skips the
  argument checks).

## Library interface

The public headers are in `include/`; the umbrella header is `tsp.h`.
The same directory also contains `tour_utils.h`, an internal helper header
that is not part of the public interface.

- `load_instance()` / `free_instance()` load and release an instance;
- `set_distance_type()` selects the metric;
- `create_initial_tour()` builds a random or nearest-neighbour tour;
- `validate_tour()` and `tour_length()` check and measure a tour;
- `improve_tour()` runs a local search with a time limit;
- `MoveFunction` lets a library user provide **their own move**: a function
  that applies at most one improving move per call and reports it through
  `improved`;
- a library user can also give `improve_tour()` **their own initial tour**.
  It is validated before the search starts and again before returning.

`SearchControl` gives a movement function the start time, the time limit and
the cursor, and lets it report how many moves it applied (`moves_done`). A custom
callback can use `search_time_status()` to check its deadline (1 = reached,
0 = not reached, -1 = error).

## Final implementation refinements

- Or-opt shifts only the cities between the removed segment and its new
  insertion position. The untouched suffix stays in place. The resulting
  cyclic array is identical to that produced by the previous two-copy method.
- Cyclic traversal uses a simple wrap-around test instead of repeated modulo
  operations in the inner loops and during complementary 2-opt reversal.

These refinements preserve the candidate enumeration order, both Or-opt
orientations, the strict negative-gain test, the search cursor, and the
original time-limit behaviour. No candidate lists, additional distance
matrix, approximation, or additional heap allocation are introduced.

## Search time limits

The default command-line search time limit is 60 seconds.
A positive finite number of seconds may be supplied as
the optional time-limit argument.

A time-limited result is not certified as a local optimum.
Only the `local_optimum` status indicates completion of a
full neighbourhood search.

The library also requires a finite, strictly positive time limit; `INFINITY`, NaN, zero and negative limits are rejected.
Floating-point gains are evaluated in long double using
the computed double distances.

The solver returns the cycle rotated to start at city 0 (city 1 on screen),
without changing any tour edge. This matches the closing-edge notation in
the assignment, even when a caller supplies a tour starting at another city.

## Reading the implementation

- `instance.c`: file loading, tour validation and tour length.
- `distance.c` and `distance.h`: the three distance formulas and the fast,
  unchecked distance used after inputs have been validated.
- `initial.c`: random permutation and nearest neighbour.
- `moves.c`: the two neighbourhood searches and the accepted-move updates.
- `solver.c`: repeat improving moves, check the deadline and validate the tour.
- `include/tour_utils.h`: shared array reversal and rotation helpers.
- `main.c`: user input, calls to the library, timing and output.

Or-opt evaluates a candidate using only the three removed and three added
edges. It moves the cities only after finding a negative gain. A temporary
array of three integers holds the displaced segment; `memmove` shifts the
remaining cities safely even when the source and destination overlap.
The implementation keeps the cursor-based 2-opt scan and shorter-segment
reversal, and the start-position-first Or-opt scan.
