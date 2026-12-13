#ifndef INITIAL_H
#define INITIAL_H

#include "instance.h"

typedef enum {
	INITIAL_RANDOM,
	INITIAL_NEAREST_NEIGHBOUR
} InitialMethod;

int create_initial_tour(const Instance *instance, int tour[], InitialMethod method);

#endif
