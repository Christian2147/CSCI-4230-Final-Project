#ifndef RNG_H
#define RNG_H

#include "ecc.h"

// Initializes the seed.
void rng_init(void);

// Generates a random 256-bit number.
void rng_generate(ECC_Int *result);

#endif