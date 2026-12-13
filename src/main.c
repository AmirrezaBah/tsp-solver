#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <errno.h>

#include "tsp.h"

#define DEFAULT_TIME_LIMIT 60.0
#define RANDOM_SEED 0
#define FILE_PREFIX "file:"


/*
WE must use a pointer in these parse functions because practically all of them
not only modify a certain characteristic of the execution passed by the user, but also
return an int to indicate the success / failure status of the function. In other words,
each f them have two different returns,each one serving a different purpose. Therefore, they
must be separated and one can use a pointer (the actual characteristic being modified), then
the indicator it can be return via a simple return command.
*/

static void print_usage(const char *program)
{
    fprintf(stderr,
        "Usage: %s <instance> <distance> <initial> <move> [time_limit]\n"
        "\n"
        "  instance    path of a TSPLIB file (NODE_COORD_SECTION)\n"
        "  distance    euclidean | rounded | manhattan\n"
        "  initial     random | nn | file:<path>\n"
        "              (file:<path> reads your own tour: n city numbers\n"
        "               from 1 to n, separated by spaces or new lines)\n"
        "  move        2opt | oropt\n"
        "  time_limit  maximum search time in seconds (default %.0f).\n"
        "              When it is reached, the best tour found so far is\n"
        "              printed.\n"
        "\n"
        "Example: %s instances/berlin52.tsp rounded nn 2opt\n",
        program, DEFAULT_TIME_LIMIT, program);
}

static int parse_distance(const char *text, DistanceType *type)
{
    if (strcmp(text, "euclidean") == 0) {
        *type = DIST_EUCLIDEAN;
    } else if (strcmp(text, "rounded") == 0) {
        *type = DIST_ROUNDED_EUCLIDEAN;
    } else if (strcmp(text, "manhattan") == 0) {
        *type = DIST_MANHATTAN;
    } else {
        fprintf(stderr, "Error: unknown distance '%s'.\n", text);
        return 0;
    }
    return 1;
}

static int parse_move(const char *text, MoveFunction *move)
{
    if (strcmp(text, "2opt") == 0) {
        *move = two_opt_move;
    } else if (strcmp(text, "oropt") == 0) {
        *move = or_opt_move;
    } else {
        fprintf(stderr, "Error: unknown move '%s'.\n", text);
        return 0;
    }
    return 1;
}

// Convert a string passed by user to a valid positive floating-point number that can then be used as the execution time limit and checks whether the input value is valid.
static int parse_time_limit(const char *text, double *limit)
{
    /* A pointer that will indicate where the numerical conversion stopped in the string. In a successful conversion, it will contain '\0' at the end.
     Points to the beginning of the text passed by use the conversion fails completely (Ex. User passes 'Hello'). If the conversion fails only partially,
     then *end contains a character other than '\0'. */
    char *end;
    double value;

    // string to double
    value = strtod(text, &end);

    if (end == text || *end != '\0' ||
        !isfinite(value) || value <= 0.0) {
        fprintf(stderr, "Error: the time limit must be a positive number.\n");
        return 0;
    }

    *limit = value;
    return 1;
}

/* Read n city numbers (1..n) from a text file into tour (0..n-1). The user can supply an initial tour manually instead of relying on a construction based on random or nn.*/
static int read_tour_file(const char *filename, int tour[], int n)
{
    FILE *file = fopen(filename, "r");
    // A general flag to see whether the operation has been successful so far. Used in conjunction with other conditions for better exception handling.
    int ok = 1;
    char token[128];

    if (file == NULL) {
        fprintf(stderr, "Error: cannot open tour file '%s'.\n", filename);
        return 0;
    }

    for (int i = 0; i < n && ok; i++) {
        char *end;
        long value;
        // fscanf() automatically skips leading whitespace.
        if (fscanf(file, "%127s", token) != 1) {
            // We invalidate a provided tour file if it contains fewer cities than expected.
            fprintf(stderr, "Error: the tour file must contain %d integers.\n", n);
            ok = 0;
            break;
        }
        errno = 0;
        // string to long integer.
        value = strtol(token, &end, 10);
        // If the number, entered by the user is too large, the strtol() sets errno = ERANGE.
        if (errno == ERANGE || end == token || *end != '\0' ||
            strlen(token) == sizeof(token) - 1 || value < 1 || value > n) {
            fprintf(stderr, "Error: invalid city number in tour file (expected 1..%d).\n", n);
            ok = 0;
        } else {
            tour[i] = (int)value - 1;
        }
    }

    if (ok && fscanf(file, "%127s", token) == 1) {
        fprintf(stderr, "Error: extra content after the %d city numbers.\n", n);
        ok = 0;
    }
    if (ferror(file)) {
        fprintf(stderr, "Error: could not read tour file.\n");
        ok = 0;
    }
    if (fclose(file) != 0) {
        fprintf(stderr, "Error: could not close tour file.\n");
        ok = 0;
    }
    return ok;
}

/* Name of the instance file without its directory. */
static const char *base_name(const char *path)
{
    // Searches for the last occurrence of a character in a string
    const char *slash = strrchr(path, '/');
    return slash == NULL ? path : slash + 1;
}

/* Free the two owned allocations before returning from main. */
static int finish_program(Instance *instance, int *tour, int status)
{
    free(tour);
    free_instance(instance);
    return status;
}

int main(int argc, char *argv[])
{
    // Defined in: include/instance.h
    Instance instance = {0};
    /*
    struct Instance {
        int n;
        City *cities;

        DistanceType distance_type;
        DistanceFunction distance_function;
    };

    */

    /* Representing a tour by city identifiers (indexes) rather than an array of complete City structs, is a lot more memory efficient, specially
     on Larger instances (Ex. For our largest instance containing 85,900 cities, a tour only requires around 343 kB with this implementation,
                          while with an array of City structs, each containing two doubles, the memory requirement rises up to around 1374 kB).
     There is also a theoretical execution-time advantage to this implementation (seeing as during 2-opt / or-opt, we frequently swap,
     reverse and relocate array elements and therefore, it can be theorized that Manipulating four-byte integers instead of sixteen-byte structures potentially provides
     potential improvements), without any changes to the complexity and asymptotic behavior.
     */
    int *tour = NULL;
    int move_count = 0;
    /* Return codes are documented in: include/solver.h.
     Here, we are simply storing the result returned by improve_tour(). We have 3 possible return values:
        0 : Error
        1 : Reached Local optimum.
        2 : Reached Time Limit.
     */
    int search_status;
    double initial_length;
    double final_length;
    double elapsed_time;
    // If the user supplies another time limit, parse_time_limit() modifies this variable through its address.
    double time_limit = DEFAULT_TIME_LIMIT;
    struct timespec start_time;
    struct timespec end_time;
    /*
    Defined in: System header time.h

    struct timespec {
        time_t tv_sec;
        long tv_nsec;
    };

    with:
        tv_sec : Whole seconds
        tv_nsec : Additional nanoseconds

    */

    /*
    Defined in: include/instance.h

    typedef enum {
        DIST_EUCLIDEAN,
        DIST_ROUNDED_EUCLIDEAN,
        DIST_MANHATTAN
    } DistanceType;
    */
    DistanceType distance_type;

    /*Defined in: include/initial.h

    typedef enum {
        INITIAL_RANDOM,
        INITIAL_NEAREST_NEIGHBOUR
    } InitialMethod;

    */
    InitialMethod initial_method = INITIAL_RANDOM;
    MoveFunction move_function;
    const char *initial_name;
    const char *tour_file = NULL;

    if (argc < 5 || argc > 6) {
        print_usage(argv[0]);
        return 1;
    }

    /* Read the options. */
    if (!parse_distance(argv[2], &distance_type) ||
        !parse_move(argv[4], &move_function) ||
        (argc == 6 && !parse_time_limit(argv[5], &time_limit))) {
        print_usage(argv[0]);
        return 1;
    }

    initial_name = argv[3];
    if (strcmp(initial_name, "random") == 0) {
        initial_method = INITIAL_RANDOM;
    } else if (strcmp(initial_name, "nn") == 0) {
        initial_method = INITIAL_NEAREST_NEIGHBOUR;
    } else if (strncmp(initial_name, FILE_PREFIX, strlen(FILE_PREFIX)) == 0 &&
               initial_name[strlen(FILE_PREFIX)] != '\0') {
        tour_file = initial_name + strlen(FILE_PREFIX);
    } else {
        fprintf(stderr, "Error: unknown initial tour '%s'.\n", initial_name);
        print_usage(argv[0]);
        return 1;
    }

    /* Use a fixed seed to make experiments reproducible. */
    srand(RANDOM_SEED);

    if (!load_instance(argv[1], &instance)) {
        return 1;
    }

    if (!set_distance_type(&instance, distance_type)) {
        return finish_program(&instance, tour, 1);
    }

    tour = malloc((size_t)instance.n * sizeof(int));
    if (tour == NULL) {
        fprintf(stderr, "Error: could not allocate memory for the tour.\n");
        return finish_program(&instance, tour, 1);
    }

    /* Create or read the initial tour. */
    if (tour_file != NULL) {
        if (!read_tour_file(tour_file, tour, instance.n)) {
            return finish_program(&instance, tour, 1);
        }
    } else if (!create_initial_tour(&instance, tour, initial_method)) {
        fprintf(stderr, "Error: could not create the initial tour.\n");
        return finish_program(&instance, tour, 1);
    }

    if (validate_tour(&instance, tour) != 1) {
        fprintf(stderr, "Error: the initial tour is not a valid tour.\n");
        return finish_program(&instance, tour, 1);
    }

    if (!tour_length(&instance, tour, &initial_length)) {
        fprintf(stderr, "Error: could not calculate the initial tour length.\n");
        return finish_program(&instance, tour, 1);
    }

    printf("Instance: %s (%d cities)\n", base_name(argv[1]), instance.n);
    printf("Distance: %s | Initial tour: %s | Move: %s | Time limit: %.1f s\n",
           argv[2], initial_name, argv[4], time_limit);
    printf("Initial tour length: %.2f\n", initial_length);

    /* Run the local search and measure its execution time. */
    if (clock_gettime(CLOCK_MONOTONIC, &start_time) == -1) {
        fprintf(stderr, "Error: could not start timer.\n");
        return finish_program(&instance, tour, 1);
    }

    search_status = improve_tour(&instance, tour, move_function,
                                 &move_count, time_limit);

    if (clock_gettime(CLOCK_MONOTONIC, &end_time) == -1) {
        fprintf(stderr, "Error: could not stop timer.\n");
        return finish_program(&instance, tour, 1);
    }

    if (search_status == 0) {
        fprintf(stderr, "Error: local search failed.\n");
        return finish_program(&instance, tour, 1);
    }

    elapsed_time = (double)(end_time.tv_sec - start_time.tv_sec)
                   + (double)(end_time.tv_nsec - start_time.tv_nsec)
                   / 1000000000.0;

    /* A successful solver call has already validated the final tour. */
    if (!tour_length(&instance, tour, &final_length)) {
        fprintf(stderr, "Error: the final tour is not valid.\n");
        return finish_program(&instance, tour, 1);
    }

    printf("Final tour length: %.2f\n", final_length);
    printf("Number of moves: %d\n", move_count);
    printf("Execution time: %.6f seconds\n", elapsed_time);

    if (search_status == 2) {
        printf("Time limit reached. Returning the best tour found so far.\n");
    } else {
        printf("Local optimum reached.\n");
    }

    /* The solver returns the cycle starting at city zero. */
    printf("Final tour:\n");
    for (int i = 0; i < instance.n; i++) {
        printf("%d ", tour[i] + 1);
    }
    printf("\n");

    /* One line that is easy to copy into the table of results. */
    printf("RESULT,%s,%s,%s,%s,%.2f,%.2f,%d,%.6f,%s\n",
           base_name(argv[1]), argv[2], initial_name, argv[4],
           initial_length, final_length, move_count, elapsed_time,
           search_status == 2 ? "time_limit" : "local_optimum");

    return finish_program(&instance, tour, 0);
}
