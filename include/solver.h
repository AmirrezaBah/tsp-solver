#ifndef SOLVER_H
#define SOLVER_H

#include "moves.h"

/*
The time limit must be finite and strictly positive (seconds).
On success, the returned cycle starts at city 0 (rotation only).
Returns:
 1 if a local optimum was reached.
 2 if the time limit was reached.
 0 if an error occurred.
*/
int improve_tour(
    const Instance *instance,
    int tour[],
    MoveFunction move_function,
    int *move_count,
    double time_limit
);

#endif
