#include <stdio.h>
#include <string.h>

#include "moves.h"
#include "distance.h"
#include "tour_utils.h"

/* The clock is read only once every TIME_CHECK_INTERVAL evaluated moves. */
#define TIME_CHECK_INTERVAL 4096

static int time_check_due(SearchControl *control, int *checks)
{
    /* When the counter (checks) reaches 4096, it resets the counter and calls search_time_status()
    to see if we have passed the imposed time limit. If not for the checks counter, we would perform
    search_time_status() at every candidate which would be extremely costly, especially on larger instances.
    The value 4096 is an implementation choice, not a mathematically optimal interval.

    */
    (*checks)++;
    if (*checks < TIME_CHECK_INTERVAL) {
        return 0;
    }
    *checks = 0;
    return search_time_status(control);
}

static int valid_arguments(const Instance *instance, const int tour[],
                           const int *improved, const SearchControl *control)
{
    return instance != NULL && tour != NULL && improved != NULL &&
           control != NULL && (*instance).cities != NULL && (*instance).n > 0 &&
           (*instance).distance_function != NULL;
}

/* The next/previous position of a valid cyclic array index. */
static int next_position(int position, int n)
{
    return position == n - 1 ? 0 : position + 1;
}

static int previous_position(int position, int n)
{
    return position == 0 ? n - 1 : position - 1;
}

/* Reverse 'count' consecutive elements of the cyclic array, from 'start'. */
static void reverse_cyclic(int tour[], int n, int start, int count)
{
    int left = start;
    int right = (start + count - 1) % n;

    for (int k = 0; k < count / 2; k++) {
        int temporary = tour[left];
        tour[left] = tour[right];
        tour[right] = temporary;
        left = next_position(left, n);
        right = previous_position(right, n);
    }
}

/*
  2-opt: replace edges (tour[i], tour[i+1]) and (tour[j], tour[j+1]) by
  (tour[i], tour[j]) and (tour[i+1], tour[j+1]). This reverses the path
  tour[i+1..j]. Reversing the other part of the cycle gives exactly the
  same cycle, so the shorter of the two parts is reversed.
 */
static void apply_two_opt(int tour[], int n, int i, int j)
{
    int inside = j - i;

    if (inside <= n / 2) {
        reverse_range(tour, i + 1, j);
    } else {
        reverse_cyclic(tour, n, next_position(j, n), n - inside);
    }
}

/*
  2-opt: examine every pair of non-adjacent tour edges, starting from the
  cursor and wrapping around. The first improving move found is applied.
  If the whole tour is scanned without finding one, the tour is a 2-opt
  local optimum.
    Searches the 2-opt neighbourhood of the current tour using
    the First Improvement strategy.

    Two non-adjacent edges (a,b) and (c,d) are selected and their
    replacement by (a,c) and (b,d) is evaluated.

    OPTIMIZATION 1: Delta-based evaluation

    Instead of constructing a candidate tour and recalculating its
    entire length, we calculate only the variation in length:

        delta = d(a,c) + d(b,d) - d(a,b) - d(c,d)

    Since our distance metrics are symmetric, reversing the internal
    segment does not change the length of its internal edges.

    This reduces candidate evaluation from O(n) to O(1), and complete
    neighbourhood evaluation from O(n^3) to O(n^2).

    The tour is physically modified only when delta < 0.

    OPTIMIZATION 2: Distance reuse

    The distance ab is calculated outside the inner loop because
    the first selected edge remains unchanged while examining
    different second edges.

    Consequently, only three new distance calculations are required
    per candidate instead of repeatedly calculating all four.

    We also use fast_distance() to reduce redundant validation
    and indirect function-call overhead.

    OPTIMIZATION 3: Search cursor

    A conventional implementation of First Improvement restarts
    neighbourhood exploration from index 0 after every accepted move.

    Instead, we store the position i at which the previous improving
    movement was found:

        control->cursor = i;

    During the next invocation, exploration begins at this position
    and proceeds cyclically:

        i = (first + pass) % (n - 1);

    For example, with 8 cities and cursor = 4:

        Conventional order: 0, 1, 2, 3, 4, 5, 6
        Our search order:  4, 5, 6, 0, 1, 2, 3

    The motivation is that restarting systematically from index 0
    may repeatedly examine many unproductive candidates before
    discovering another improvement.

    Starting near the previous improvement may allow us to find
    the next improvement sooner, reducing unnecessary evaluations.

    However, this is a heuristic search-order optimization, not a
    mathematically optimal exploration strategy.

    An accepted movement can create new improving opportunities
    anywhere in the tour, including positions before the cursor.
    Therefore, restarting from the cursor is not guaranteed to be
    faster than restarting from index 0.

    Moreover, changing the exploration order under First Improvement
    can lead to different search trajectories and different final
    local optima.

    Nevertheless, the cyclic traversal guarantees that no candidate
    is systematically excluded. If no improvement is found and the
    deadline does not interrupt the search, the entire neighbourhood
    is examined.

    The cursor changes the order of exploration, not its completeness
    or its worst-case asymptotic complexity.

    OPTIMIZATION 4: Shorter-segment reversal

    Once an improvement is found, apply_two_opt() reverses the shorter
    of the two complementary segments of the cyclic tour.

    Both reversals produce the same undirected cycle because our
    distance metrics are symmetric.

    This reduces the number of swaps required to apply the movement,
    ensuring that at most half of the tour is reversed.

    OPTIMIZATION 5: Periodic deadline verification

    The clock is read every 4096 candidate checks rather than for
    every candidate, reducing timing-related computational overhead.

    NUMERICAL PRECISION

    The delta is calculated using long double arithmetic to reduce
    rounding errors during addition and subtraction.

    Individual distances are still calculated as double, meaning
    that numerical errors are reduced but not entirely eliminated.

    FIRST IMPROVEMENT AND TERMINATION

    The first candidate satisfying delta < 0 is immediately applied.
    The improvement flag, movement count and cursor are updated,
    and control is returned to improve_tour().

    First Improvement avoids systematically exploring the entire
    neighbourhood before accepting a movement, unlike Best Improvement.

    However, it does not guarantee the best available movement or
    the global optimum of the TSP.

    If the entire neighbourhood is examined without finding an
    improving movement, a 2-opt local optimum has been reached
    under the implemented distance arithmetic.

    Each invocation applies at most one improving movement.
    Repeated invocations are managed by improve_tour() in solver.c.

    Returns 1 on successful execution and 0 on technical failure.
    The improved flag indicates whether a movement was applied,
    while SearchControl communicates whether the deadline was reached.
*/
int two_opt_move(const Instance *instance, int tour[],
                 int *improved, SearchControl *control)
{
    int n;
    int checks = 0;
    int first;

    if (!valid_arguments(instance, tour, improved, control)) {
        fprintf(stderr, "Error: invalid arguments in two_opt_move.\n");
        return 0;
    }

    n = (*instance).n;
    *improved = 0;
    control->moves_done = 0;

    if (n < 4) {
        return 1;
    }

    first = control->cursor > 0 ? control->cursor % (n - 1) : 0;

    for (int pass = 0; pass < n - 1; pass++) {
        //  i represents the position of the first selected edge.
        int i = (first + pass) % (n - 1);
        int a = tour[i];
        int b = tour[i + 1];
        double ab = fast_distance(instance, a, b);

        for (int j = i + 2; j < n; j++) {
            int c;
            int d;
            int time_status;
            long double delta;

            /* The first and last edges share the city tour[0]. */
            if (i == 0 && j == n - 1) {
                continue;
            }

            time_status = time_check_due(control, &checks);
            if (time_status < 0) {
                fprintf(stderr, "Error: could not read the timer in 2-opt.\n");
                return 0;
            }
            if (time_status > 0) {
                return 1;
            }

            c = tour[j];
            d = tour[next_position(j, n)];

            delta = ((long double)fast_distance(instance, a, c)
                     + fast_distance(instance, b, d))
                    - ((long double)ab + fast_distance(instance, c, d));

            if (delta < 0.0) {
                apply_two_opt(tour, n, i, j);
                *improved = 1;
                control->moves_done = 1;
                control->cursor = i;
                return 1;
            }
        }
    }

    return 1;
}

/*
 * Apply an Or-opt move.
 *
 * The segment is tour[start .. start+length-1] (indices taken modulo n, so
 * it may wrap around the end of the array). Once the segment is removed,
 * the remaining cities form the cycle q ... p, where q follows the segment.
 * 'edge' is the index in that list of the city e: the segment is inserted
 * between e and the city that follows it, in the same direction or reversed.
 *
 * To keep the code simple, the array is first rotated so that the segment
 * starts at index 0. After the rotation, the remaining cities are
 * tour[length .. n-1], so the index of e is simply tour[length + edge].
 */
static void apply_or_opt(int tour[], int n, int start, int length,
                         int edge, int reversed)
{
    int segment[3];

    // So that the candidate segment is found at the beginning of the tour array.
    rotate_left(tour, n, start);

    for (int i = 0; i < length; i++) {
        segment[i] = tour[i];
    }

    /* Shift only the cities from q through e. The suffix after e is
     * already in its final position, so it need not be copied twice. */
    memmove(tour, tour + length, (size_t)(edge + 1) * sizeof(int));

    for (int i = 0; i < length; i++) {
        int segment_index = reversed ? length - 1 - i : i;
        tour[edge + 1 + i] = segment[segment_index];
    }
}

/*
 * Or-opt: for every segment of 1, 2 or 3 consecutive cities (including the
 * segments that wrap around the end of the array) and for every other edge
 * (e, f) of the tour, try to insert the segment between e and f, in the
 * original direction and reversed. The search starts at the cursor and
 * wraps around. The first improving move found is applied.
 */
int or_opt_move(const Instance *instance, int tour[],
                int *improved, SearchControl *control)
{
    int n;
    int checks = 0;
    int first;

    if (!valid_arguments(instance, tour, improved, control)) {
        fprintf(stderr, "Error: invalid arguments in or_opt_move.\n");
        return 0;
    }

    n = (*instance).n;
    *improved = 0;
    control->moves_done = 0;

    if (n < 4) {
        return 1;
    }

    first = control->cursor > 0 ? control->cursor % n : 0;

    for (int pass = 0; pass < n; pass++) {
        int start = (first + pass) % n;
        int p = tour[previous_position(start, n)];

        for (int length = 1; length <= 3 && length <= n - 2; length++) {
            int s1 = tour[start];
            int s2 = tour[(start + length - 1) % n];
            int q_position = (start + length) % n;
            int q = tour[q_position];
            /* Gain of closing the hole left by the segment. */
            long double old_segment_edges = (long double)fast_distance(instance, p, s1)
                                            + fast_distance(instance, s2, q);
            long double pq = fast_distance(instance, p, q);

            /*
             * The cities outside the segment, in tour order, are
             * q = r[0], r[1], ..., r[n-length-1] = p. The insertion edges
             * are (r[k], r[k+1]); the edge (p, q) is where the segment
             * already is, so it is skipped.
             */
            int position = q_position;
            for (int k = 0; k < n - length - 1; k++) {
                int e = tour[position];
                position = next_position(position, n);
                int f = tour[position];
                long double ef = fast_distance(instance, e, f);
                int time_status;

                time_status = time_check_due(control, &checks);
                if (time_status < 0) {
                    fprintf(stderr, "Error: could not read the timer in Or-opt.\n");
                    return 0;
                }
                if (time_status > 0) {
                    return 1;
                }

                for (int reversed = 0; reversed <= (length > 1); reversed++) {
                    long double insertion;
                    long double delta;

                    if (reversed) {
                        insertion = (long double)fast_distance(instance, e, s2)
                                    + fast_distance(instance, s1, f);
                    } else {
                        insertion = (long double)fast_distance(instance, e, s1)
                                    + fast_distance(instance, s2, f);
                    }

                    delta = (pq + insertion) - (old_segment_edges + ef);

                    if (delta < 0.0) {
                        apply_or_opt(tour, n, start, length, k, reversed);
                        *improved = 1;
                        control->moves_done = 1;
                        /* After relocation the array has rotated; restart at index 0. */
                        control->cursor = 0;
                        return 1;
                    }
                }
            }
        }
    }

    return 1;
}
