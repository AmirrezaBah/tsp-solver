#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <limits.h>

#include "instance.h"

/* Remove whitespace at the beginning and end of a string */
static char *trim(char *text)
{
    char *end;

    while (*text == ' ' || *text == '\t' ||
           *text == '\n' || *text == '\r') {
        text++;
    }

    end = text + strlen(text);

    while (end > text &&
           (*(end - 1) == ' ' || *(end - 1) == '\t' ||
            *(end - 1) == '\n' || *(end - 1) == '\r')) {
        end--;
    }

    *end = '\0';

    return text;
}

/*
 * Read one complete line from a file.
 *
 * Returns:
 *  1: a line was successfully read.
 *  0: end of file.
 * -1: reading error or line too long.
 */
static int read_file_line(FILE *file, char line[], size_t size)
{
    size_t length;
    int character;

    if (fgets(line, (int)size, file) == NULL) {
        if (ferror(file)) {
            fprintf(stderr, "Error: could not read instance file.\n");
            return -1;
        }

        return 0;
    }

    length = strlen(line);

    if (length > 0 && line[length - 1] == '\n') {
        return 1;
    }

    character = fgetc(file);

    if (character == '\n' || character == EOF) {
        if (character == EOF && ferror(file)) {
            fprintf(stderr, "Error: could not read instance file.\n");
            return -1;
        }

        return 1;
    }

    while (character != '\n' && character != EOF) {
        character = fgetc(file);
    }

    fprintf(stderr, "Error: instance file contains an excessively long line.\n");
    return -1;
}

/* Release the memory used by an instance */
void free_instance(Instance *instance)
{
    if (instance == NULL) {
        return;
    }

    free((*instance).cities);

    (*instance).cities = NULL;
    (*instance).n = 0;
    (*instance).distance_function = NULL;
}

/* Load a TSP instance from a target file */
int load_instance(const char *filename, Instance *instance)
{
    FILE *file;
    Instance temp = {0};
    char line[1024];
    int section_found = 0;
    int coordinate_count = 0;
    int success = 1;
    int line_status;
    int *seen = NULL;

    if (filename == NULL || instance == NULL) {
        fprintf(stderr, "Error: invalid arguments in load_instance.\n");
        return 0;
    }

    file = fopen(filename, "r");

    if (file == NULL) {
        fprintf(stderr, "Error: cannot open file '%s'.\n", filename);
        return 0;
    }

    /* Read the header */
    while ((line_status = read_file_line(file, line, sizeof(line))) == 1) {
        char *colon;
        char *key;
        char *value;
        char *text = trim(line);

        if (strcmp(text, "NODE_COORD_SECTION") == 0) {
            section_found = 1;
            break;
        }

        if (strcmp(text, "EDGE_WEIGHT_SECTION") == 0) {
            fprintf(stderr, "Error: explicit distance matrices are not supported.\n");
            success = 0;
            break;
        }

        colon = strchr(text, ':');

        if (colon == NULL) {
            continue;
        }

        *colon = '\0';
        key = trim(text);
        value = trim(colon + 1);

        if (strcmp(key, "DIMENSION") == 0) {
            char *end;
            long n;

            errno = 0;
            n = strtol(value, &end, 10);

            if (errno == ERANGE || end == value ||
                *trim(end) != '\0' || n <= 0 || n > INT_MAX) {
                fprintf(stderr, "Error: invalid DIMENSION.\n");
                success = 0;
                break;
            }

            temp.n = (int)n;
        }
    }

    if (line_status < 0) {
        success = 0;
    }

    if (success && (!section_found || temp.n <= 0)) {
        fprintf(stderr, "Error: missing DIMENSION or NODE_COORD_SECTION.\n");
        success = 0;
    }

    /* Allocate memory for coordinates and city IDs */
    if (success) {
        temp.cities = calloc((size_t)temp.n, sizeof(City));
        seen = calloc((size_t)temp.n, sizeof(int));

        if (temp.cities == NULL || seen == NULL) {
            fprintf(stderr, "Error: memory allocation failed.\n");
            success = 0;
        }
    }

    /* Read city coordinates */
    while (success &&
           (line_status = read_file_line(file, line, sizeof(line))) == 1) {
        long id;
        char *end;
        char *start = trim(line);
        double x;
        double y;
        char extra;

        if (strcmp(start, "EOF") == 0) {
            break;
        }

        if (start[0] == '\0') {
            continue;
        }

        errno = 0;
        id = strtol(start, &end, 10);
        if (errno == ERANGE || end == start ||
            (*end != ' ' && *end != '\t') ||
            sscanf(end, "%lf %lf %c", &x, &y, &extra) != 2) {
            fprintf(stderr, "Error: invalid coordinate line.\n");
            success = 0;
            break;
        }

        if (!isfinite(x) || !isfinite(y)) {
            fprintf(stderr, "Error: city coordinates must be finite numbers.\n");
            success = 0;
            break;
        }

        if (id < 1 || id > temp.n || seen[id - 1]) {
            fprintf(stderr, "Error: invalid or duplicate city ID.\n");
            success = 0;
            break;
        }

        temp.cities[id - 1].x = x;
        temp.cities[id - 1].y = y;

        seen[id - 1] = 1;
        coordinate_count++;
    }

    if (success && line_status < 0) {
        success = 0;
    }

    if (success && coordinate_count != temp.n) {
        fprintf(stderr, "Error: expected %d cities, found %d.\n",
                temp.n, coordinate_count);
        success = 0;
    }

    free(seen);

    if (fclose(file) != 0) {
        fprintf(stderr, "Error: could not close instance file.\n");
        success = 0;
    }

    if (!success) {
        free(temp.cities);
        return 0;
    }

    temp.distance_type = DIST_EUCLIDEAN;
    *instance = temp;

    return 1;
}

/*
  Calculates the total length of a cyclic tour using the selected
  distance metric.

  The modulo operation (i + 1) % n ensures that the last city is
  connected back to the first city without storing it twice.

  We use get_distance() rather than fast_distance() because this
  public library function must handle potentially invalid arguments.

  During a successful execution, the complete tour length is
  calculated only four times:
  - In main.c, before local search, to obtain the initial length.
  - In solver.c, before local search, to verify the initial length.
  - In solver.c, after local search, to verify the final length.
  - In main.c, after local search, to obtain the final length.

  Neither 2-opt nor Or-opt recalculates the entire tour length when
  evaluating candidate movements. Instead, we use a delta-based
  approach that calculates the difference between the sum of the
  added edges and the sum of the removed edges.

  Delta = length of added edges - length of removed edges.

  If delta < 0, the movement is improving and is immediately
  applied according to the First Improvement strategy.

  This reduces the time complexity of evaluating a candidate
  from O(n) to O(1), and consequently the complexity of evaluating
  the complete neighbourhood from O(n^3) to O(n^2).

  For 85,900 cities, a complete 2-opt neighbourhood contains
  approximately 3.69 billion candidate movements:

  - Complete length recalculation: 316.91 trillion distance
    calculations.
  - Delta-based evaluation: at most 14.76 billion distance
    calculations, even before accounting for distance reuse.

  This represents a theoretical reduction by a factor of 21,475
  in the number of distance calculations, not a measured speedup.

  Applying an accepted movement may still require O(n) time
  because the tour array must be modified.

  Complexity of tour_length():
  - Time: O(n).
  - Auxiliary space: O(1).

  Returns 1 on success and 0 on failure.
  The calculated length is returned through the length pointer.

 */
int tour_length(const Instance *instance, const int tour[], double *length)
{
    double total = 0.0;
    double distance;

    if (instance == NULL || tour == NULL || length == NULL ||
        (*instance).n <= 0) {
        fprintf(stderr, "Error: invalid arguments in tour_length.\n");
        return 0;
    }

    for (int i = 0; i < (*instance).n; i++) {
        int current = tour[i];
        // The modulo operator allows us to close the cycle without storing the starting city twice.
        int next = tour[(i + 1) % (*instance).n];

        if (!get_distance(instance, current, next, &distance)) {
            return 0;
        }

        total += distance;

        if (!isfinite(total)) {
            fprintf(stderr, "Error: tour length is not finite.\n");
            return 0;
        }
    }

    *length = total;

    return 1;
}

/*
  Validates that the tour is a permutation of all n cities that are present in the target instance.

  A temporary array "visited" of n integers is allocated using calloc(),
  which initializes every element to 0.

  visited[city] == 0: the city has not yet been encountered.
  visited[city] == 1: the city has already been encountered.

  For each city in the tour, we check whether its identifier belongs
  to [0, n-1] and whether it has already been encountered.
  If either condition is violated, the entire tour is invalid.
  Otherwise, the city is marked as visited.

  Since the tour contains n positions, checking that all identifiers
  are valid and distinct guarantees that every city appears exactly once.

  Using a marking array provides O(1) duplicate detection per city,
  reducing the overall time complexity from O(n^2) with naive pairwise
  comparisons to O(n), at the cost of O(n) auxiliary memory.

  For 85,900 cities:
  - Naive approach: approximately 3.69 billion pairwise comparisons.
  - Our approach: only 85,900 city inspections and array initialization.
  - Additional memory: approximately 336 KiB (4-byte integers).

  The visited array is temporary and is freed before returning.
  The original tour remains unchanged.

  Return values:
   1: valid tour.
   0: invalid tour (duplicate or invalid city identifier).
  -1: invalid arguments or memory allocation failure.
 */
int validate_tour(const Instance *instance, const int tour[])
{
    int *visited;

    if (instance == NULL || tour == NULL ||
        (*instance).n <= 0 || (*instance).cities == NULL) {
        fprintf(stderr, "Error: invalid arguments in validate_tour.\n");
        return -1;
    }

    /*
        visited[city] == 0: the city has not yet been encountered.
        visited[city] == 1: the city has already been encountered.
    */
    visited = calloc((size_t)(*instance).n, sizeof(int));

    if (visited == NULL) {
        fprintf(stderr, "Error: memory allocation failed in validate_tour.\n");
        return -1;
    }

    for (int i = 0; i < (*instance).n; i++) {
        if (tour[i] < 0 || tour[i] >= (*instance).n || visited[tour[i]]) {
            free(visited);
            return 0;
        }

        visited[tour[i]] = 1;
    }

    free(visited);

    return 1;
}
