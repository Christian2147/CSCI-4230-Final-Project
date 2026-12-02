#ifndef RNG_H
#define RNG_H

#include <time.h>
#include <stdint.h>

#define ECC_LIMBS 4

typedef struct {
    uint64_t limb[ECC_LIMBS];
} ECC_Int;


// generates a random 256-bit number. self-seeds using time.
void random(ECC_int result);

#endif