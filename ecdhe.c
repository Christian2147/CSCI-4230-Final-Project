#include "ecdhe.h"

// Generate ecdhe keypair using ecc
ECC_KeyPair ecdhe_generate_keypair(const ECC_Curve *curve) {
    ECC_KeyPair keypair = ecc_generate_keypair(curve);

    return keypair;
}

// Compute the necessary shared secret to establish a secure connection
int ecdhe_compute_shared_secret(const ECC_Curve *curve, const ECC_Int *private_key, const ECC_Point *remote_public_key, ECC_Int *shared_secret) {
    // Calculate shared point -> S = private_key * remote_public_key
    ECC_Point shared_point = ecc_scalar_multiply(curve, private_key, remote_public_key);

    // Point cannot be infinity
    if (shared_point.infinity) {
        return 0;
    }

    // x-coordinate is shared secret
    *shared_secret = shared_point.x;

    return 1;
}

