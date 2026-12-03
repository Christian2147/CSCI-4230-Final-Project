#include "hmac.h"
#include "sha256.h"

#include <stdlib.h>
#include <string.h>

#define HMAC_BLOCK_SIZE 64

int hmac_sha256(
    const uint8_t *key,
    size_t key_length,
    const uint8_t *message,
    size_t message_length,
    uint8_t mac[HMAC_SHA256_SIZE]
) {
    uint8_t key_block[HMAC_BLOCK_SIZE] = {0};
    uint8_t inner_hash[HMAC_SHA256_SIZE];

    // Hash a key longer than 64 bytes
    if (key_length > HMAC_BLOCK_SIZE) {
        sha256(key, key_length, key_block);
    } 
    else {
        memcpy(key_block, key, key_length);
    }

    // Create padded keys
    uint8_t inner_key[HMAC_BLOCK_SIZE];
    uint8_t outer_key[HMAC_BLOCK_SIZE];

    for (int i = 0; i < HMAC_BLOCK_SIZE; i++) {
        inner_key[i] = key_block[i] ^ 0x36;
        outer_key[i] = key_block[i] ^ 0x5c;
    }

    uint8_t *inner_input = malloc(HMAC_BLOCK_SIZE + message_length);

    // Malloc failed
    if (inner_input == NULL) {
        return 0;
    }

    memcpy(inner_input, inner_key, HMAC_BLOCK_SIZE);
    memcpy(inner_input + HMAC_BLOCK_SIZE, message, message_length);

    // Calculate inner hash
    sha256(inner_input, HMAC_BLOCK_SIZE + message_length, inner_hash);

    free(inner_input);

    // Construct outer inptu
    uint8_t outer_input[HMAC_BLOCK_SIZE + HMAC_SHA256_SIZE];

    memcpy(outer_input, outer_key, HMAC_BLOCK_SIZE);
    memcpy(outer_input + HMAC_BLOCK_SIZE, inner_hash, HMAC_SHA256_SIZE);

    // Calculating final HMAC
    sha256(outer_input, sizeof(outer_input), mac);

    return 1;
}

int hmac_sha256_verify(
    const uint8_t *key,
    size_t key_length,
    const uint8_t *message,
    size_t message_length,
    const uint8_t mac[HMAC_SHA256_SIZE]
) {
    uint8_t calculated_mac[HMAC_SHA256_SIZE];

    // Calculate MAC
    int mac_calculation_result = hmac_sha256(key, key_length, message, message_length, calculated_mac);

    if (mac_calculation_result == 0) {
        return 0;
    }

    // Check difference
    uint8_t difference = 0;
    for (int i = 0; i < HMAC_SHA256_SIZE; i++) {
        uint8_t byte_difference = calculated_mac[i] ^ mac[i];

        difference = difference | byte_difference;
    }

    // Check if equal
    if (difference == 0) {
        return 1;
    }
    else {
        return 0;
    }
}