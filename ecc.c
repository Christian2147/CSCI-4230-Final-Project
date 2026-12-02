#include <stdio.h>
#include <stdint.h>
#include "ecc.h"

// Return completely 0ed out 256 bit integer
static ECC_Int ecc_zero(void) {
    ECC_Int result = {{0, 0, 0, 0}};

    return result;
}

// Returns 256 bit integer representation of 1
static ECC_Int ecc_one(void) {
    ECC_Int result = {{1, 0, 0, 0}};

    return result;
}

// Adds two 256 bit integers together
static ECC_Int ecc_int_add(const ECC_Int *a, const ECC_Int *b) {
    // Start with 0
    ECC_Int result = ecc_zero();

    // Store carry here if it exists
    uint64_t carry = 0;

    // For each of the ECC limbs (There should be 4 of them)
    for (int i = 0; i < ECC_LIMBS; i++) {
        // First add them together
        uint64_t sum = a->limb[i] + b->limb[i];
        uint64_t carry1 = 0;

        // Check if there is a carry from just adding the two values
        if (sum < a->limb[i]) {
            carry1 = 1;
        }

        // Add previous carry if it exists
        uint64_t sum_with_carry = sum + carry;
        uint64_t carry2 = 0;

        // Check for carry again
        if (sum_with_carry < sum) {
            carry2 = 1;
        }

        // Store result for this limb
        result.limb[i] = sum_with_carry;

        // If there was a carry both times, carry on to next limb
        if (carry1 == 1 || carry2 == 1) {
            carry = 1;
        }
    }

    return result;
}

static ECC_Int ecc_int_sub(const ECC_Int *a, const ECC_Int *b) {
    // Start with 0
    ECC_Int result = ecc_zero();

    uint64_t borrow = 0;

    // Loop through each of the 4 limbs
    for (int i = 0; i < ECC_LIMBS; i++) {
        // First subtract the two individual limbs
        uint64_t difference = a->limb[i] - b->limb[i];
        uint64_t borrow1 = 0;

        // If the number being subtracted is larger, there will be a borrow
        if (a->limb[i] < b->limb[i]) {
            borrow1 = 1;
        }

        // Now subtract the borrow if it existed from the previous limb
        uint64_t difference_with_borrow = difference - borrow;
        uint64_t borrow2 = 0;

        // Check for borrow again
        if (difference < borrow) {
            borrow2 = 1;
        }

        // Store result for limb
        result.limb[i] = difference_with_borrow;

        // carry over borrow to next limb if it happened both times
        if (borrow1 == 1 || borrow2 == 1) {
            borrow = 1;
        }
    }

    // Return the final result
    return result;
}

// Get a specific bit in a 256 bit integer
// bit = index of the bit
// value = the 256 bit integer
static int ecc_int_get_bit(const ECC_Int *value, int bit) {
    // Which of the 4 limbs its in
    int limb_index = bit / 64;

    // Which bit in that limb
    int bit_index = bit % 64;

    // First get the limb
    uint64_t limb = value->limb[limb_index];

    // Shift to that bit index
    uint64_t shifted = limb >> bit_index;

    // Get the bit
    uint64_t bit_value = shifted & 1;

    // Return the bit (0 or 1)
    return (int)bit_value;
}

// Return infinity as 256 bit integer
static ECC_Point ecc_point_infinity(void) {
    ECC_Point result;

    result.x = ecc_zero();
    result.y = ecc_zero();
    result.infinity = 1;

    return result;
}

// Compare 2 256 bit integers
int ecc_int_compare(const ECC_Int *a, const ECC_Int *b) {
    // Loop through all the limbs starting with the most significant
    // Keep looping until two different ones are found
    for (int i = ECC_LIMBS - 1; i >= 0; i--) {
        // IF a is larger, return 1
        if (a->limb[i] > b->limb[i]) {
            return 1;
        }

        // b is larger, return -1
        if (a->limb[i] < b->limb[i]) {
            return -1;
        }
    }

    // No limbs have larger values = values are equal = return 0
    return 0;
}

// Check if a specific 256 integer is 0
int ecc_int_is_zero(const ECC_Int *value) {
    for (int i = 0; i < ECC_LIMBS; i++) {
        if (value->limb[i] != 0) {
            return 0;
        }
    }

    return 1;
}

// Convert 32 byte big endian value to ECC int
// bytes[0] = most significant
// bytes[1] = least significant
ECC_Int ecc_int_from_bytes(const uint8_t bytes[32]) {
    ECC_Int result = ecc_zero();

    // Loop through all th ebytes
    for (int i = 0; i < 32; i++) {
        // Get which limb its supposed to be in
        int limb_index = 3 - (i / 8);

        // Get which index the bytes is in
        int byte_index = i % 8;

        // Get th evalue of the byte
        uint64_t byte_value = (uint64_t)bytes[i];

        // Find out how much to shift it by based on its significance
        int shift_amount = byte_index * 8;
        uint64_t shifted_byte = byte_value << shift_amount;

        // Add that to total
        if (shifted_byte != 0) {
            result.limb[limb_index] = result.limb[limb_index] + shifted_byte;
        }
    }

    return result;
}

// Performs (a + b) mod p
// Precondition:
// 0 <= a < p
// 0 <= b < p
// Made this limitation because ECC operates within a finite field
ECC_Int ecc_mod_add(const ECC_Int *a, const ECC_Int *b, const ECC_Int *p) {
    // b - p
    ECC_Int p_minus_b = ecc_int_sub(p, b);

    // Check if previous result is equal to a
    int compare_value = ecc_int_compare(a, &p_minus_b);

    // If a is greater
    if (compare_value >= 0) {
        // Subtract the value from a
        ECC_Int result = ecc_int_sub(a, &p_minus_b);

        return result;
    }

    // Otherwise, return the added result
    ECC_Int add_result = ecc_int_add(a, b);

    return add_result;
}

// Perform (a - b) mod p
// Precondition:
// 0 <= a < p
// 0 <= b < p
// Made this limitation because ECC operates within a finite field
ECC_Int ecc_mod_sub(const ECC_Int *a, const ECC_Int *b, const ECC_Int *p) {
    int compare_result = ecc_int_compare(a, b);

    // If a is larger
    if (compare_result >= 0) {
        // a - b
        ECC_Int sub_result = ecc_int_sub(a, b);

        return sub_result;
    }

    // If b is equal to or larger
    // Subtract a
    ECC_Int difference = ecc_int_sub(b, a);

    // Subtract p from that difference
    ECC_Int result = ecc_int_sub(p, &difference);

    return result;
}

// Perform (a * b) mod p
// Precondition:
// 0 <= a < p
// 0 <= b < p
// Made this limitation because ECC operates within a finite field
ECC_Int ecc_mod_mul(const ECC_Int *a, const ECC_Int *b, const ECC_Int *p) {
    ECC_Int result = ecc_zero();
    ECC_Int current = *a;

    // Perform binary multiplication
    // Add current if bit is 1
    // Double current everytime
    // All operations are mod p
    for (int i = 0; i < 256; i++) {
        int bit = ecc_int_get_bit(b, i);

        if (bit) {
            result = ecc_mod_add(&result, &current, p);
        }

        current = ecc_mod_add(&current, &current, p);
    }

    return result;
}

// Calculate a^exponent mod p
static ECC_Int ecc_mod_pow(const ECC_Int *a, const ECC_Int *exponent, const ECC_Int *p) {
    // Start with 1
    ECC_Int result = ecc_one();
    ECC_Int base = *a;

    // Loop through all 256 bits
    for (int i = 0; i < 256; i++) {
        // Get the current bit
        int bit = ecc_int_get_bit(exponent, i);

        // If bit is 1, multiply by the current square
        if (bit) {
            result = ecc_mod_mul(&result, &base, p);
        }

        // Uses repeated squaring
        base = ecc_mod_mul(&base, &base, p);
    }

    return result;
}

// Calculates result = a^(-1) mod p
// Fermats little therom: a^(-1) = a^(p - 2) mod p
// Preconditions:
// p MUST be prime
// a != 0
// p > 1
// a < p
int ecc_mod_inverse(const ECC_Int *a, const ECC_Int *p, ECC_Int *result) {
    ECC_Int one = ecc_one();

    // p > 1
    if (ecc_int_is_zero(p) || ecc_int_compare(p, &one) <= 0) {
        return 0;
    }

    // a < p
    if (ecc_int_compare(a, p) >= 0) {
        return 0;
    }

    // a != 0
    if (ecc_int_is_zero(a)) {
        return 0;
    }

    // Calculate p - 2
    ECC_Int two = {{2, 0, 0, 0}};
    ECC_Int exponent = ecc_int_sub(p, &two);

    // Calculate a^(p - 2) mod p
    *result = ecc_mod_pow(a, &exponent, p);

    // Return success
    return 1;
}

ECC_Point ecc_scalar_multiply(ECC_Curve *curve, const ECC_Int *scalar, ECC_Point *point) {
    ECC_Point result = ecc_point_infinity();
    ECC_Point current = *point;

    for (int i = 0; i < 256; i++) {
        if (ecc_int_get_bit(scalar, i)) {
            result = ecc_point_add(curve, &result, &current);
        }
        current = ecc_point_double(curve, &current);
    }
    return result;
}

int ecc_is_on_curve(ECC_Curve *curve, ECC_Point *point) {
    if (point->infinity) return 1;
    // y^2 mod p
    ECC_Int lhs = ecc_mod_mul(&point->y, &point->y, &curve->p);
    // x^3 + ax + b mod p
    ECC_Int x2 = ecc_mod_mul(&point->x, &point->x, &curve->p);
    ECC_Int x3 = ecc_mod_mul(&x2, &point->x, &curve->p);
    ECC_Int ax = ecc_mod_mul(&curve->a, &point->x, &curve->p);
    ECC_Int rhs = ecc_mod_add(&x3, &ax, &curve->p);
    rhs = ecc_mod_add(&rhs, &curve->b, &curve->p);
    return ecc_int_compare(&lhs, &rhs) == 0;
}