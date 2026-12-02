#include "rng.h"
#include <time.h>
#include <unistd.h>

static uint64_t seed = 4;

void rng_init(void) {
    seed = (uint64_t)time(NULL);
    seed ^= (uint64_t)clock() << 32;
    seed ^= (uint64_t)getpid();
}

void rng_generate(ECC_Int *result) {
    for (int i = 0; i < ECC_LIMBS; i++) {
        uint64_t a = 16807;
        uint64_t m = 2147483647;
        uint64_t c = 2095261271;

        seed = (a * seed + c) % m;
        uint64_t random_1 = seed;

        seed = (a * seed + c) % m;
        uint64_t random_2 = seed;

        result->limb[i] = random_1 * random_2 * 3;
    }
}