#ifndef DISTANCE_H
#define DISTANCE_H

#include <math.h>
#include "instance.h"

/* Select the distance metric */
int set_distance_type(Instance *instance, DistanceType type);

/* Distance calculation functions */
double euclidean_distance(const Instance *instance, int city_a, int city_b);
double rounded_euclidean_distance(const Instance *instance, int city_a, int city_b);
double manhattan_distance(const Instance *instance, int city_a, int city_b);

/*
  Fast distance used inside the heavy loops (moves, nearest neighbour).

  It gives exactly the same values as the three functions above, but it
  does not check its arguments and it is not called through a function
  pointer, so the compiler can inline it.
  The caller must make sure that the instance is valid and that
  both cities are between 0 and n - 1.

 It was observed that calculating distances is one of the most frequently performed operations in initialization, as well as local optimization.
 Therefore, it was inferred that finding a work-around , alternative that executes faster, without any checks could potentially improve
 the quality of a finalized tour, especially when studied under the context of a time limit (by allowing the solver to study and consider more moves).

 We provide two ways of calculating distances: a defensive, validated interface and a faster interface for situations where the arguments are already known to be valid.

  Unlike get_distance(), this function avoids repeated argument
  validation, result validation and indirect function calls through
  a function pointer. It assumes that its arguments are already valid.

  Although both approaches have O(1) time complexity, reducing the
  overhead of each calculation can significantly improve execution time.
  For example, Nearest Neighbour on 85,900 cities performs approximately
  3.69 billion distance calculations. An additional overhead of only
  5 nanoseconds per calculation would accumulate to about 18.45 seconds.

  static: gives the function internal linkage, allowing its definition
  in a header included by multiple source files without linking conflicts.

  inline: encourages the compiler to substitute the function body
  directly at the call site, potentially eliminating function-call
  overhead and enabling further compiler optimizations.

  Defining the function in the header makes its implementation visible
  to each calling translation unit. Combined with the -O2 compilation
  option, this facilitates inlining. However, inlining is not guaranteed,
  and the compiler can also inline functions without the inline keyword.

  The mathematical formulas and asymptotic complexity remain unchanged.
  The optimization reduces practical computational overhead.
 */
static inline double fast_distance(const Instance *instance, int city_a, int city_b)
{
    double dx = (*instance).cities[city_a].x - (*instance).cities[city_b].x;
    double dy = (*instance).cities[city_a].y - (*instance).cities[city_b].y;

    switch ((*instance).distance_type) {
        case DIST_ROUNDED_EUCLIDEAN:
            return floor(sqrt(dx * dx + dy * dy) + 0.5);

        case DIST_MANHATTAN:
            return fabs(dx) + fabs(dy);

        default:
            return sqrt(dx * dx + dy * dy);
    }
}

#endif
