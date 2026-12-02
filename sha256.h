#ifndef SHA256_H
#define SHA256_H

#include <stdint.h>
#include <stddef.h>

#define SHA256_CHUNK_SIZE 32
#define SHA256_BLOCK_SIZE  64

// Computes 32 byte SHA-256 hash of data
void sha256(const uint8_t *data, size_t len, uint8_t hash[SHA256_CHUNK_SIZE]);

// Computes keyed 32 byte HMAC SHA256 over data using the 256 bit ECC shared secret
void hmac_sha256(const uint64_t key_limbs[4], const uint8_t *data, size_t len, uint8_t mac[SHA256_CHUNK_SIZE]);

#endif