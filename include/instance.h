
#ifndef INSTANCE_H
#define INSTANCE_H

/* Coordinates of one city */
typedef struct {
    double x;
    double y;
} City;

/* Distance metric selected by the user */
typedef enum {
    DIST_EUCLIDEAN,
    DIST_ROUNDED_EUCLIDEAN,
    DIST_MANHATTAN
} DistanceType;

/* Forward declaration */
typedef struct Instance Instance;

/* Function used to calculate the distance between two cities
We use the return type double, while in reality rounded euclidean return an int, so that we can points to all three of our distance functions using this type.
This way, our 3 distance functions can be passed around using a uniform function pointer rather than using a pointer for rounded euclidean and another one for
Manhattan + euclidean.
*/
typedef double (*DistanceFunction)(const Instance *, int, int);

/* Main TSP instance (File) structure */
struct Instance {
    int n;
    City *cities;

    DistanceType distance_type;
    DistanceFunction distance_function;
};

/* Load into an empty Instance; free an existing instance before reusing it. */
int load_instance(const char *filename, Instance *instance);
void free_instance(Instance *instance);

/* Calculate the distance between two cities */
int get_distance(
    const Instance *instance,
    int city_a,
    int city_b,
    double *distance
);

/* Calculate the total length of a tour */
int tour_length(
    const Instance *instance,
    const int tour[],
    double *length
);

/*
 * Validate a tour.
 *
 * Returns:
 *  1: the tour is valid.
 *  0: the tour is an invalid permutation.
 * -1: validation could not be completed.
 */
int validate_tour(const Instance *instance, const int tour[]);

#endif
