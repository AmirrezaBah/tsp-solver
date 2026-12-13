#include <math.h>
#include <stdio.h>
#include "tsp.h"

int main(void)
{
    Instance instance = {0};
    int tour[] = {0, 1, 2, 3};
    int moves = 0;
    const double invalid[] = {INFINITY, -INFINITY, NAN, 0.0, -1.0};

    if (!load_instance("examples/square.tsp", &instance))
        return 1;
    if (!set_distance_type(&instance, DIST_ROUNDED_EUCLIDEAN)) {
        free_instance(&instance);
        return 1;
    }
    for (unsigned i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        if (improve_tour(&instance, tour, two_opt_move, &moves, invalid[i]) != 0) {
            fprintf(stderr, "Library accepted an invalid deadline.\n");
            free_instance(&instance);
            return 1;
        }
    }
    if (improve_tour(&instance, tour, two_opt_move, &moves, 5.0) != 1) {
        free_instance(&instance);
        return 1;
    }
    free_instance(&instance);
    puts("Library deadline tests passed.");
    return 0;
}
