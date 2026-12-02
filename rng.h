#ifndef RNG_H
#define RNG_H

#include <stdint.h>

#define ECC_LIMBS 4

typedef struct {
    uint64_t limb[ECC_LIMBS];
} ECC_Int;

// Initializes the seed.
void rng_init(void);

// Generates a random 256-bit number.
void random(ECC_Int *result);

#endif