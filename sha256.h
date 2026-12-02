#ifndef SHA256_H
#define SHA256_H

#include <stdint.h>
#include <stddef.h>

#define SHA256_CHUNK_SIZE 32
#define SHA256_BLOCK_SIZE  64

// Computes 32 byte SHA-256 hash of data
void sha256(const uint8_t *data, size_t len, uint8_t hash[SHA256_CHUNK_SIZE]);

#endif