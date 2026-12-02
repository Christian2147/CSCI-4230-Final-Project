#include "ecdsa.h"
#include "rng.h"

// Generate signing keypair
ECC_KeyPair ecdsa_generate_keypair(const ECC_Curve *curve) {
    ECC_KeyPair keypair = ecc_generate_keypair(curve);

    return keypair;
}

// Sign a message with ecdsa
int ecdsa_sign(const ECC_Curve *curve, const ECC_Int *private_key, const ECC_Int *message_hash, ECC_Int *signature_r, ECC_Int *signature_s) {
    // read message hash
    ECC_Int hash = ecc_mod(message_hash, &curve->n);

    // Generate a valid signiture
    while(1) {
        // Generate random nonce 1 <= k < n
        ECC_Int k;
        k = ecc_generate_private_key(&curve->n);

        // initialize generator
        ECC_Point generator;
        generator.x = curve->gx;
        generator.y = curve->gy;
        generator.infinity = 0;

        // k * G
        ECC_Point point;
        point = ecc_scalar_multiply(curve, &k, &generator);

        // Point should not be infinite
        if (point.infinity) {
            continue;
        }

        *signature_r = ecc_mod(&point.x, &curve->n);

        if (ecc_int_is_zero(signature_r)) {
            continue;
        }

        // Invert k
        ECC_Int k_inverse;
        int inverse_status = ecc_mod_inverse(&k, &curve->n, &k_inverse);

        if (inverse_status == 0) {
            return 0;
        }

        // Private key * r mod n
        ECC_Int product = ecc_mod_mul(private_key, signature_r, &curve->n);

        // Calculate s
        ECC_Int temp = ecc_mod_add(&hash, &product, &curve->n);
        *signature_s = ecc_mod_mul(&k_inverse, &temp, &curve->n);

        // s cant be 0
        if (ecc_int_is_zero(signature_s)) {
            continue;
        }

        return 1;
    }
}

// Verifies ecdsa signiture
int ecdsa_verify(const ECC_Curve *curve, const ECC_Point *public_key, const ECC_Int *message_hash, const ECC_Int *signature_r, const ECC_Int *signature_s) {
    // Signiture r and s cannot be 0
    // Verification fails otherwise
    if (ecc_int_is_zero(signature_r) || ecc_int_is_zero(signature_s)) {
        return 0;
    }

    // They cant be larger than n either
    if (ecc_int_compare(signature_r, &curve->n) >= 0 || ecc_int_compare(signature_s, &curve->n) >= 0) {
        return 0;
    }

    ECC_Int hash = ecc_mod(message_hash, &curve->n);

    // Get inverse of signiture
    ECC_Int w;
    int inverse_result = ecc_mod_inverse(signature_s, &curve->n, &w);

    if (inverse_result == 0) {
        return 0;
    }

    ECC_Int u1 = ecc_mod_mul(&hash, &w, &curve->n);
    ECC_Int u2 = ecc_mod_mul(signature_r, &w, &curve->n);

    // Inititialize generator
    ECC_Point generator;
    generator.x = curve->gx;
    generator.y = curve->gy;
    generator.infinity = 0;

    // P1 = u1 * G
    // P2 = u2 * Q
    ECC_Point point1 = ecc_scalar_multiply(curve, &u1, &generator);
    ECC_Point point2 = ecc_scalar_multiply(curve, &u2, public_key);

    // Add point 1 and point 2
    ECC_Point point = ecc_point_add(curve, &point1, &point2);

    // Point should not be infinite
    if (point.infinity) {
        return 0;
    }

    // result = point.x mod n
    ECC_Int result = ecc_mod(&point.x, &curve->n);

    // Perform final validation check
    int validation_check = ecc_int_compare(&result, signature_r);

    // Hceck if validation check passes
    if (validation_check == 1) {
        return 1;
    }
    else {
        return 0;
    }
}


