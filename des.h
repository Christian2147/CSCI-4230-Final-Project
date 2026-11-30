#ifndef DES_H
#define DES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>

#include "des_tables.h"

// 8 B -> 64 b
#define DES_BLOCK_SIZE 8

#define BUFFER_SIZE 1024


// Turns a 256-bit input into a 64-bit master key.
uint64_t generate_masterkey(uint64_t input[4]);

// Generates the 16 48-bit subkeys from the 64-bit master key.
void generate_subkeys(uint64_t key, uint64_t subkeys[16]);

// Encrypts a single 64-bit block.
uint64_t des_encrypt_block(uint64_t block, const uint64_t subkeys[16]);

// Decrypts a single 64-bit block.
uint64_t des_decrypt_block(uint64_t block, const uint64_t subkeys[16]);

// Applies a permutation table to an input block.
uint64_t permute_bits(uint64_t input, const uint8_t table[], size_t input_size, size_t output_size);

// The fiestal function F.
uint32_t feistel_function_F(uint32_t right_half, uint64_t subkey);

// Encrypts a 8192-bit buffer with a 256-bit input key.
void des_encrypt_buffer(char* buffer, size_t buffer_size, uint64_t input[4]);

// Decrypts a 8192-bit buffer with a 256-bit input key.
void des_decrypt_buffer(char* buffer, size_t buffer_size, uint64_t input[4]);

#endif