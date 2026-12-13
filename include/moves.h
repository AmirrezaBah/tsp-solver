#ifndef MOVES_H
#define MOVES_H

#include <time.h>
#include "instance.h"

/* Information shared between the solver and the movement functions. */
typedef struct {
    struct timespec start_time;
    double time_limit;
    int time_limit_reached;
    int moves_done;
    /*
     * Position in the tour where the next search should start. The built-in
     * movement functions update it so that, after a move, the search resumes
     * near that move instead of starting again from the beginning of the
     * tour. It never changes which moves are examined: a call that finds no
     * improving move has always looked at the complete neighbourhood.
     * Custom movement functions may ignore it.
     */
    int cursor;
} SearchControl;

/*
 * The built-in movement callbacks apply at most one improving move per call.
 * The solver calls the selected callback repeatedly until no improvement
 * is found or the time limit is reached.
 *
 * Returns 1 on success and 0 on error. The parameter improved is set to 1
 * when a move was applied and 0 when no improving move was found.
 * moves_done can report the number of moves applied by a custom callback.
 *
 * The tour is a cycle: the built-in moves may rotate the array, so the city
 * stored in tour[0] is not guaranteed to stay the same.
 */
typedef int (*MoveFunction)(
    const Instance *instance,
    int tour[],
    int *improved,
    SearchControl *control
);

/* Check the search deadline: 1 = reached, 0 = not reached, -1 = error.
 * Custom callbacks can use this helper during long searches. */
int search_time_status(SearchControl *control);

/* Direct calls require a valid permutation, a selected distance metric and
 * an initialized SearchControl. improve_tour validates the initial tour
 * before calling these functions; the callback must preserve validity. */
int two_opt_move(
    const Instance *instance,
    int tour[],
    int *improved,
    SearchControl *control
);

int or_opt_move(
    const Instance *instance,
    int tour[],
    int *improved,
    SearchControl *control
);

#endif
