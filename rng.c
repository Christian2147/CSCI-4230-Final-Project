#include "rng.h"
#include <time.h>
#include <stdint.h>


void random(ECC_int result) {
    uint64_t seed = (uint64_t)time(NULL);

    for (int i = 0; i < 4; i++) {
        uint64_t a = 16807;
        uint64_t m = 2147483647;
        uint64_t c = 2095261271;

        seed = (a * seed + c) % m;
        uint64_t random_1 = seed;

        seed = (a * seed + c) % m;
        uint64_t random_2 = seed;

        result[i] = random_1 * random_2 * 3;
    }


}