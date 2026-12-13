#include <stdio.h>
#include <stdlib.h>
#include "initial.h"
#include "distance.h"

static void shuffle_tour(int tour[], int n)
{
    for (int i = n - 1; i > 1; i--) {
        // A TSP tour is cyclic: changing the starting position alone does not change the solution.
        // We simply exclue tour[0] from shuffling to maintain a consistent representation of the tour.
        int j = 1 + rand() % i;

        int temp = tour[i];
        tour[i] = tour[j];
        tour[j] = temp;
    }
}

static int create_random_tour(const Instance *instance, int tour[])
{
    if (instance == NULL || tour == NULL || (*instance).n <= 0) {
        fprintf(stderr, "Error: invalid argument in create_random_tour.\n");
        return 0;
    }

    for (int i = 0; i < (*instance).n; i++) {
        tour[i] = i;
    }

    shuffle_tour(tour, (*instance).n);
    return 1;
}

/*
    Constructs an initial tour using the Nearest Neighbour algorithm.

    Starting from city 0, the algorithm repeatedly selects the closest
    unvisited city and adds it to the tour until all cities are visited.

    OPTIMIZATION 1: Shrinking array of unvisited cities

    Instead of using a visited[] marking array and traversing all n cities
    during each search, we maintain a remaining[] array containing only
    the unvisited cities within its logically active portion.

    remaining_count represents the logical size of this array, which
    decreases after each city selection. Its allocated capacity remains
    unchanged throughout the construction.

    A traditional marking-array approach performs n(n-1) inner-loop
    iterations, whereas our implementation performs:

        (n-1) + (n-2) + ... + 1 = n(n-1)/2

    For 85,900 cities:
    - Traditional approach: 7,378,724,100 iterations.
    - Our approach:         3,689,362,050 iterations.

    This eliminates 50% of the inner-loop iterations and avoids repeated
    visited-city checks. However, the number of actual distance
    calculations remains unchanged.

    OPTIMIZATION 2: Constant-time removal

    After adding the nearest city to the tour, we remove it from the
    remaining array using:

        remaining_count--;
        remaining[nearest] = remaining[remaining_count];

    Instead of shifting all subsequent elements, we overwrite the
    selected element with the last active element and decrease the
    logical size of the array.

    For example:

        Before removal: {1, 2, 3, 4, 5}
        Selected city: 3
        After removal:  {1, 2, 5, 4, 5}
        Logical array:  {1, 2, 5, 4}

    The final element is ignored because it lies outside the logical
    size of the array.

    This is possible because the order of the unvisited cities does not
    matter: every remaining city is examined during each search.

    This reduces the worst-case complexity of a single removal from
    O(n) to O(1), and the cumulative removal complexity from O(n^2)
    to O(n).

    OPTIMIZATION 3: Fast distance calculations

    We use fast_distance() to avoid redundant argument validation and
    indirect function calls during intensive distance calculations.
    The finite-result check is retained for numerical safety.

    DETERMINISM

    If two cities have equal distances from the current city, the city
    with the smaller identifier is selected. This ensures that the
    result does not depend on the internal ordering of remaining[].

    COMPLEXITY

    - Array initialization: O(n).
    - Searching for nearest cities: O(n^2).
    - All city removals: O(n).
    - Overall time complexity: O(n^2).
    - Auxiliary space complexity: O(n).

    Although the overall asymptotic complexity remains O(n^2), these
    optimizations reduce unnecessary computational overhead without
    restricting the search or sacrificing solution quality.

    The numerical comparisons are theoretical operation counts, not
    experimentally measured speedups.

    The temporary remaining[] array is freed after construction.
    The resulting tour remains stored in the caller's tour array.

    Returns 1 on success and 0 on failure.
*/

static int create_nearest_neighbour_tour(const Instance *instance, int tour[])
{
    int n;
    /* List containing only the unvisited cities. */
    int *remaining;
    int remaining_count;

    if (instance == NULL || tour == NULL || (*instance).n <= 0) {
        fprintf(stderr, "Error: invalid argument in create_nearest_neighbour_tour.\n");
        return 0;
    }

    if ((*instance).cities == NULL || (*instance).distance_function == NULL) {
        fprintf(stderr, "Error: coordinates or distance function are missing.\n");
        return 0;
    }

    n = (*instance).n;
    remaining = malloc((size_t)n * sizeof(int));

    if (remaining == NULL) {
        fprintf(stderr, "Error: could not allocate the list of unvisited cities.\n");
        return 0;
    }

    tour[0] = 0;
    remaining_count = n - 1;

    for (int i = 0; i < remaining_count; i++) {
        remaining[i] = i + 1;
    }

    for (int i = 1; i < n; i++) {
        int current = tour[i - 1];
        /* Index of the nearest unvisited city; -1 means none yet. */
        int nearest = -1;
        double shortest_distance = 0.0;

        for (int r = 0; r < remaining_count; r++) {
            int j = remaining[r];
            /* Unchecked distance: the indexes are always valid here */
            double distance = fast_distance(instance, current, j);
            if (!isfinite(distance)) {
                fprintf(stderr, "Error: invalid distance in nearest neighbour.\n");
                free(remaining);
                return 0;
            }

            /* Prefer a shorter distance, then the smaller city number on a tie. */
            if (nearest == -1 || distance < shortest_distance ||
                (distance == shortest_distance && j < remaining[nearest])) {
                nearest = r;
                shortest_distance = distance;
            }
        }

        if (nearest == -1) {
            fprintf(stderr, "Error: could not find an unvisited city.\n");
            free(remaining);
            return 0;
        }

        tour[i] = remaining[nearest];

        /* Remove the chosen city: put the last city of the list in its place */
        remaining_count--;
        remaining[nearest] = remaining[remaining_count];
    }

    free(remaining);
    return 1;
}

int create_initial_tour(const Instance *instance, int tour[], InitialMethod method)
{
    if (instance == NULL || tour == NULL) {
        fprintf(stderr, "Error: invalid argument in create_initial_tour.\n");
        return 0;
    }

    switch (method) {
        case INITIAL_RANDOM:
            return create_random_tour(instance, tour);

        case INITIAL_NEAREST_NEIGHBOUR:
            return create_nearest_neighbour_tour(instance, tour);

        default:
            fprintf(stderr, "Error: invalid initial solution method.\n");
            return 0;
    }
}
