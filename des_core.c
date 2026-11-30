#include "des.h"
#include "des_tables.h" 
#include <stdio.h>     
#include <string.h>
#include <stdint.h>
#include <stddef.h>


/**
 * @brief Turns a 256-bit input into a 64-bit master key.
 *
 * @param input The input from ECC (256 bits)
 * @param key The output of generation (64 bits)
 * @return The result of the generation (64 bits).
 */
uint64_t generate_masterkey(uint64_t input[4]) {
    uint64_t key = 0;
    // For all bits 1-64, 4-way XOR all arrays of input and put the result into key.
    for (int i = 63; i >= 0; i--) {
        uint64_t input_bit_1 = (input[0] >> i) & 1ULL;
        uint64_t input_bit_2 = (input[1] >> i) & 1ULL;
        uint64_t input_bit_3 = (input[2] >> i) & 1ULL;
        uint64_t input_bit_4 = (input[3] >> i) & 1ULL;

        uint64_t key_bit = input_bit_1 ^ input_bit_2 ^ input_bit_3 ^ input_bit_4;

        key |= key_bit << i;
    }

    return key;
}

/**
 * @brief Applies a permutation table to an input block.
 *
 * @param input The input to permute (up to 64 bits).
 * @param table The permutation table (e.g. IP, P, E, etc.).
 * @param input_size Input size in bits.
 * @param output_size Output size in bits.
 * @return The result of the permutation (up to 64 bits).
 */
uint64_t permute_bits(uint64_t input, const uint8_t table[], size_t input_size, size_t output_size) {
    
    uint64_t output = 0;

    for (size_t i = 0; i < output_size; i++) {
        
        // table[i] gives the FIPS position (1-based)
        uint8_t input_bit_pos_fips = table[i]; 

        // Convert the FIPS position to a bitwise index
        uint8_t src_bit_index = (uint8_t)input_size - input_bit_pos_fips;

        // Extract the individual bit from the input
        uint64_t bit_value = (input >> src_bit_index) & 1ULL;

        // Calculate the destination position in the output
        uint8_t dst_bit_index = (uint8_t)output_size - 1 - (uint8_t)i;

        // Write the bit to the output
        output |= (bit_value << dst_bit_index);
    }
    
    return output;
}


/**
 * @brief The Feistel function F
 * * Performs the 4 steps: Expansion, XOR, Substitution, Permutation.
 * @param right_half The 32 bits of the right half (R)
 * @param subkey The 48-bit subkey for this round (K)
 * @return The 32-bit output of the F function
 */
uint32_t feistel_function_F(uint32_t right_half, uint64_t subkey) {
    
    // 1. Expansion (E-Box): 32 bits -> 48 bits
    uint64_t expanded_R = permute_bits(right_half, E_BOX, 32, 48);

    // 2. XOR with the Key
    uint64_t xor_result = expanded_R ^ subkey;

    // 3. Substitution (S-BOX): 48 bits -> 32 bits
    uint32_t sbox_output = 0;

    // Iterate over the 8 S-BOXes
    for (int i = 0; i < 8; i++) {
        
        // Extract the 6-bit block for this S-BOX
        uint8_t six_bits = (uint8_t)((xor_result >> (42 - i * 6)) & 0x3F); // 0x3F is 00111111

        // The ROW consists of the 2 outer bits (bit 5 and bit 0)
        uint8_t b1 = (six_bits >> 5) & 0x01; // Isolate bit 5 (b1)
        uint8_t b6 = (six_bits & 0x01);       // Isolate bit 0 (b6)
        uint8_t row = (b1 << 1) | b6;         // Combine: (b1, b6)
        
        // The COLUMN consists of the 4 inner bits (bits 4-1)
        uint8_t col = (six_bits >> 1) & 0x0F; // Isolate bits 4,3,2,1

        // Perform the lookup in the S-BOX
        uint8_t s_value = S_BOX[i][row][col]; // s_value is a number from 0-15 (4 bits)
        
        // Add this 4-bit value to our output
        sbox_output |= ((uint32_t)s_value << (28 - i * 4));
    }

    // 4. Permutation (P-Box): 32 bits -> 32 bits
    uint32_t final_F_result = (uint32_t)permute_bits(sbox_output, P_BOX, 32, 32);

    return final_F_result;
}


/**
 * @brief Encrypts a single 64-bit block using the Feistel network.
 */
uint64_t des_encrypt_block(uint64_t block, const uint64_t subkeys[16]) {

    // 1. Initial Permutation (IP)
    uint64_t permuted_block = permute_bits(block, IP, 64, 64);

    // 2. Split into L0 and R0
    uint32_t L = (uint32_t)(permuted_block >> 32); 
    uint32_t R = (uint32_t)(permuted_block & 0xFFFFFFFF);

    // 3. 16 Encryption Rounds
    for (int i = 0; i < 16; i++) {
        
        uint32_t F_result = feistel_function_F(R, subkeys[i]);
        uint32_t temp_L = L;
        L = R;
        R = temp_L ^ F_result;
    }
    
    // 4. Combine and perform the final swap
    uint64_t combined = ((uint64_t)R << 32) | (uint64_t)L;

    // 5. Final Permutation (IP-1)
    uint64_t ciphertext = permute_bits(combined, IP_INV, 64, 64);

    return ciphertext;
}

/**
 * @brief Decrypts a single 64-bit block.
 */
uint64_t des_decrypt_block(uint64_t block, const uint64_t subkeys[16]) {
    
    // 1. Initial Permutation (IP)
    uint64_t permuted_block = permute_bits(block, IP, 64, 64);

    // 2. Split
    uint32_t L = (uint32_t)(permuted_block >> 32);
    uint32_t R = (uint32_t)(permuted_block & 0xFFFFFFFF);

    // 3. 16 Decryption Rounds (KEYS IN REVERSE ORDER)
    for (int i = 15; i >= 0; i--) { // <-- THE ONLY DIFFERENCE
        
        uint32_t F_result = feistel_function_F(R, subkeys[i]);
        uint32_t temp_L = L;
        L = R;
        R = temp_L ^ F_result;
    }

    // 4. Combine and perform the final swap
    uint64_t combined = ((uint64_t)R << 32) | (uint64_t)L;

    // 5. Final Permutation (IP-1)
    uint64_t plaintext = permute_bits(combined, IP_INV, 64, 64);

    return plaintext;
}


/**
 * @brief Generates the 16 48-bit subkeys from the 64-bit master key.
 */
void generate_subkeys(uint64_t key, uint64_t subkeys[16]) {
    
    // 1. Apply PC-1 (64 bits -> 56 bits)
    uint64_t key_56 = permute_bits(key, PC1, 64, 56);

    // 2. Split into C and D (28 bits each)
    uint32_t C = (uint32_t)((key_56 >> 28) & 0x0FFFFFFF); // 0x0FFFFFFF is a mask of 28 '1' bits
    uint32_t D = (uint32_t)(key_56 & 0x0FFFFFFF);

    // 3. 16 Key Generation Rounds
    for (int i = 0; i < 16; i++) {
        
        // 3a. Get the shift amount for this round
        int shift = KEY_SHIFTS[i];

        // 3b. Perform a left rotation by 'shift' bits (on 28 bits)
        C = ((C << shift) & 0x0FFFFFFF) | (C >> (28 - shift));
        D = ((D << shift) & 0x0FFFFFFF) | (D >> (28 - shift));

        // 3c. Combine C and D into a 56-bit block
        uint64_t combined_CD = ((uint64_t)C << 28) | D;

        // 3d. Apply PC-2 (56 bits -> 48 bits) and save the subkey
        subkeys[i] = permute_bits(combined_CD, PC2, 56, 48);
    }
}


/**
 * @brief Encrypts the buffer from atm.c/bank.c with an input size parameter for verification and an input key from
 * the ecc implementation.
 */
void des_encrypt_buffer(char *buffer, size_t buffer_size, uint64_t input[4]) {
    // Size verification
    if (buffer_size != 1024) {
        fprintf(stderr, "Buffer must be exactly 8192 bits (1024 bytes).\n");
        return;
    }
    // Create master key and subkeys
    uint64_t master_key = generate_masterkey(input);
    uint64_t subkeys[16];

    generate_subkeys(master_key, subkeys);

    // Encrypt 128 64-bit blocks
    for (size_t i = 0; i < buffer_size; i += 8) {
        uint64_t block;

        memcpy(&block, buffer + i, sizeof(uint64_t));
        block = des_encrypt_block(block, subkeys);
        memcpy(buffer + i, &block, sizeof(uint64_t));
    }
}


/**
 * @brief Decrypts the buffer from atm.c/bank.c with an input size parameter for verification and an input key from
 * the ecc implementation.
 */
void des_decrypt_buffer(char *buffer, size_t buffer_size, uint64_t input[4]) {
    // Size verification
    if (buffer_size != 1024) {
        fprintf(stderr, "Buffer must be exactly 8192 bits (1024 bytes).\n");
        return;
    }

    // Generate master key and subkeys
    uint64_t master_key = generate_masterkey(input);
    uint64_t subkeys[16];

    generate_subkeys(master_key, subkeys);

    // Decrypt 128 64-bit blocks
    for (size_t i = 0; i < buffer_size; i += 8) {
        uint64_t block;

        memcpy(&block, buffer + i, sizeof(uint64_t));
        block = des_decrypt_block(block, subkeys);
        memcpy(buffer + i, &block, sizeof(uint64_t));
    }
}
