#include <stdio.h>
#include <time.h>
#include <math.h>
#include <limits.h>

#include "solver.h"
#include "tour_utils.h"

/* The caller guarantees that the city occurs in the tour. */
static void rotate_to_city(int tour[], int n, int city)
{
    int position = 0;
    while (tour[position] != city) {
        position++;
    }
    // Rotate the entire array so that the target city occupies index 0.
    rotate_left(tour, n, position);
}

/* Check whether the search time limit has been reached

Defined in moves.h:

typedef struct {
    struct timespec start_time;
    double time_limit;
    int time_limit_reached;
    int moves_done;
    int cursor;
} SearchControl;

*/
int search_time_status(SearchControl *control)
{
    struct timespec current_time;
    double elapsed_time;

    if (control == NULL) {
        return -1;
    }

    /* Using CLOCK_MONOTONIC instead of CLOCK_REALTIME prevents the production of an incorrect elapsed time measure
    that can be caused by manual time adjustment of the system's clock.
    */
    if (clock_gettime(CLOCK_MONOTONIC, &current_time) == -1) {
        return -1;
        // To capture potential errors, generated when wanting to calculate time elapsed.
    }

    elapsed_time = (double)(current_time.tv_sec - control->start_time.tv_sec)
                   + (double)(current_time.tv_nsec - control->start_time.tv_nsec)
                   / 1000000000.0;

    if (elapsed_time >= control->time_limit) {
        control->time_limit_reached = 1;
        return 1;
    }

    return 0;
}

int improve_tour(const Instance *instance, int tour[],
                 MoveFunction move_function, int *move_count,
                 double time_limit)
{
    int improved = 1;
    int validation_status;
    int time_status;
    SearchControl control;
    double length;

    if (instance == NULL || tour == NULL ||
        move_function == NULL || move_count == NULL ||
        !isfinite(time_limit) || time_limit <= 0.0) {
        fprintf(stderr, "Error: invalid arguments in improve_tour.\n");
        return 0;
    }

    *move_count = 0;

    /* Validate the initial tour supplied by the caller */
    validation_status = validate_tour(instance, tour);

    if (validation_status == 0) {
        fprintf(stderr, "Error: the supplied initial tour is invalid.\n");
        return 0;
    }

    if (validation_status < 0) {
        return 0;
    }

    if (!tour_length(instance, tour, &length)) {
        return 0;
    }

    /* Unlike the timer in main.c that oversees to the time limit of the execution in general,
    the time limit hear barely controls how long a local search can take. */

    if (clock_gettime(CLOCK_MONOTONIC, &control.start_time) == -1) {
        fprintf(stderr, "Error: could not start timer.\n");
        return 0;
    }

    control.time_limit = time_limit;
    control.time_limit_reached = 0;
    control.moves_done = 0;
    control.cursor = 0;

    while (improved && !control.time_limit_reached) {
        time_status = search_time_status(&control);

        if (time_status < 0) {
            fprintf(stderr, "Error: could not read timer.\n");
            return 0;
        }

        // Here, we use break, not return 0, because we still need to validate and return the solution obtained so far is the time limit is reached.
        if (time_status > 0) {
            break;
        }

        /* Before calling the movement function, we assume that no improvement has yet been found in this iteration.
        We don't reset control.cursor because the cursor must preserve its value between successive movement-function calls;
        that's the entire purpose and the potential optimization gain from the cursor-based search.
        */
        improved = 0;
        control.moves_done = 0;

        if (move_function(instance, tour, &improved, &control) != 1) {
            fprintf(stderr, "Error: local search move failed.\n");
            return 0;
        }

        if (improved != 0 && improved != 1) {
            fprintf(stderr, "Error: movement function returned an invalid status.\n");
            return 0;
        }

        if (improved) {
            /* A move function that does not report its moves counts as one */
            int count = control.moves_done > 0 ? control.moves_done : 1;
            if (count > INT_MAX - *move_count) {
                fprintf(stderr, "Error: move count overflow.\n");
                return 0;
            }
            *move_count += count;
        }

        /* Check the deadline again after the movement function returns */
        time_status = search_time_status(&control);

        if (time_status < 0) {
            fprintf(stderr, "Error: could not read timer.\n");
            return 0;
        }
    }

    /* Validate the final tour, including when the time limit was reached */
    validation_status = validate_tour(instance, tour);

    if (validation_status == 0) {
        fprintf(stderr, "Error: local search produced an invalid tour.\n");
        return 0;
    }

    if (validation_status < 0) {
        return 0;
    }

    // Normalize the tour array so that city index 0 is at 1st position.
    rotate_to_city(tour, (*instance).n, 0);
    if (!tour_length(instance, tour, &length)) {
        return 0;
    }

    if (control.time_limit_reached) {
        return 2;
    }

    return 1;
}
