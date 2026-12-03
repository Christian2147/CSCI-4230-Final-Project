#ifndef HMAC_H
#define HMAC_H

#include <stdint.h>
#include "sha256.h"

#define HMAC_SHA256_SIZE 32

int hmac_sha256(
    const uint8_t *key,
    size_t key_length,
    const uint8_t *message,
    size_t message_length,
    uint8_t mac[HMAC_SHA256_SIZE]
);

int hmac_sha256_verify(
    const uint8_t *key,
    size_t key_length,
    const uint8_t *message,
    size_t message_length,
    const uint8_t mac[HMAC_SHA256_SIZE]
);

#endif