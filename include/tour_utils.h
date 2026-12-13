#ifndef TOUR_UTILS_H
#define TOUR_UTILS_H

/* Internal helpers: the caller supplies valid array indices. */
static void reverse_range(int tour[], int left, int right)
{
    while (left < right) {
        int temporary = tour[left];
        tour[left] = tour[right];
        tour[right] = temporary;
        left++;
        right--;
    }
}

/* Three reversals rotate the array without allocating another array.
 Rotates the tour array to the left using three successive reversals.

    The array is divided into two segments A and B, where A contains
    the first "shift" elements.

    1. Reverse segment A.
    2. Reverse segment B.
    3. Reverse the entire array.

    AB -> reverse(A)B -> reverse(A)reverse(B) -> BA

    Example: rotate_left(tour, 7, 3)

        Initial:    {0, 1, 2, 3, 4, 5, 6}
        Reversal 1: {2, 1, 0, 3, 4, 5, 6}
        Reversal 2: {2, 1, 0, 6, 5, 4, 3}
        Reversal 3: {3, 4, 5, 6, 0, 1, 2}

    Repeated single-position shifting requires O(n^2) time in the
    worst case. Using a full temporary array requires O(n) time
    but also O(n) auxiliary memory.

    The three-reversal algorithm combines O(n) time with O(1)
    auxiliary space, performing at most n swaps.

    Since the TSP tour is cyclic, rotation preserves all edges
    and the mathematical length of the tour.

    Used in moves.c to bring a selected Or-opt segment to the
    beginning of the array, simplifying its relocation.

    Also used in solver.c to normalize the final tour so that
    it starts at city 0.

    Rotation is performed only when applying an accepted Or-opt
    movement or normalizing the final tour, not during candidate
    evaluation.

    The caller must provide a valid shift in [0, n-1].



 */
static void rotate_left(int tour[], int n, int shift)
{
    if (shift == 0) {
        return;
    }
    reverse_range(tour, 0, shift - 1);
    reverse_range(tour, shift, n - 1);
    reverse_range(tour, 0, n - 1);
}

#endif
