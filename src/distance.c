#include <stdio.h>
#include <math.h>

#include "distance.h"

/* Check whether the arguments of a distance function are valid */
static int valid_distance_arguments(
    const Instance *instance,
    int city_a,
    int city_b
)
{
    if (instance == NULL || (*instance).cities == NULL ||
        (*instance).n <= 0) {
        return 0;
    }

    if (city_a < 0 || city_a >= (*instance).n ||
        city_b < 0 || city_b >= (*instance).n) {
        return 0;
    }

    return 1;
}

/* Ordinary Euclidean distance */
double euclidean_distance(const Instance *instance, int city_a, int city_b)
{
    double dx;
    double dy;

    if (!valid_distance_arguments(instance, city_a, city_b)) {
        return NAN;
    }

    dx = (*instance).cities[city_a].x - (*instance).cities[city_b].x;
    dy = (*instance).cities[city_a].y - (*instance).cities[city_b].y;

    return sqrt(dx * dx + dy * dy);
}

/* Euclidean distance rounded to the nearest integer */
double rounded_euclidean_distance(const Instance *instance, int city_a, int city_b)
{
    double distance;

    distance = euclidean_distance(instance, city_a, city_b);

    if (!isfinite(distance)) {
        return NAN;
    }

    return floor(distance + 0.5);
}

/* Manhattan distance */
double manhattan_distance(const Instance *instance, int city_a, int city_b)
{
    double dx;
    double dy;

    if (!valid_distance_arguments(instance, city_a, city_b)) {
        return NAN;
    }

    dx = fabs((*instance).cities[city_a].x - (*instance).cities[city_b].x);
    dy = fabs((*instance).cities[city_a].y - (*instance).cities[city_b].y);

    return dx + dy;
}

/* Select the distance calculation function */
int set_distance_type(Instance *instance, DistanceType type)
{
    if (instance == NULL) {
        fprintf(stderr, "Error: instance is NULL.\n");
        return 0;
    }

    switch (type) {
        case DIST_EUCLIDEAN:
            (*instance).distance_function = euclidean_distance;
            break;

        case DIST_ROUNDED_EUCLIDEAN:
            (*instance).distance_function = rounded_euclidean_distance;
            break;

        case DIST_MANHATTAN:
            (*instance).distance_function = manhattan_distance;
            break;

        default:
            fprintf(stderr, "Error: invalid distance type.\n");
            return 0;
    }

    (*instance).distance_type = type;

    return 1;
}

/* Get the distance between two cities */
int get_distance(
    const Instance *instance,
    int city_a,
    int city_b,
    double *distance
)
{
    double result;

    if (instance == NULL || distance == NULL) {
        fprintf(stderr, "Error: invalid argument in get_distance.\n");
        return 0;
    }

    if ((*instance).n <= 0 || city_a < 0 || city_a >= (*instance).n ||
        city_b < 0 || city_b >= (*instance).n) {
        fprintf(stderr, "Error: invalid city index or number of cities.\n");
        return 0;
    }

    if ((*instance).cities == NULL || (*instance).distance_function == NULL) {
        fprintf(stderr, "Error: coordinates or distance function are missing.\n");
        return 0;
    }

    result = (*instance).distance_function(instance, city_a, city_b);

    if (!isfinite(result)) {
        fprintf(stderr, "Error: distance calculation produced an invalid value.\n");
        return 0;
    }

    *distance = result;

    return 1;
}
