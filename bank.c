#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "ecc.h"
#include "des.h"
#include "rng.h"
#include "ecdhe.h"
#include "ecdsa.h"
#include "sha256.h"
#include "hmac.h"

#define PORT 8080
#define BUFFER_SIZE 1024

int main(void) {
    char *buffer = calloc(BUFFER_SIZE, sizeof(char));

    if (buffer == NULL) {
        perror("calloc");

        return EXIT_FAILURE;
    }

    // Use TCP to establish a reliable connection
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        perror("socket");
        free(buffer);

        return EXIT_FAILURE;
    }

    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    int bind_value = bind(server_fd, (struct sockaddr *)&address, sizeof(address));

    if (bind_value < 0) {
        perror("bind");
        free(buffer);
        close(server_fd);

        return EXIT_FAILURE;
    }

    int listen_value = listen(server_fd, 1);

    if (listen_value < 0) {
        perror("listen");
        free(buffer);
        close(server_fd);

        return EXIT_FAILURE;
    }

    printf("Bank server listening on port %d...\n", PORT);

    int client_fd = accept(server_fd, NULL, NULL);

    if (client_fd < 0) {
        perror("accept");
        free(buffer);
        close(server_fd);

        return EXIT_FAILURE;
    }

    // Connection success message
    printf("ATM connected!\n");

    // KEY EXCHANGE 
    // Definition of standard secp256k1 curve
    ECC_Curve curve = {
        .p  = {{0xFFFFFFFEFFFFFC2FULL, 0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL}},
        .a  = {{0ULL, 0ULL, 0ULL, 0ULL}},
        .b  = {{7ULL, 0ULL, 0ULL, 0ULL}},
        .gx = {{0x59F2815B16F81798ULL, 0x029BFCDB2DCE28D9ULL, 0x55A06295CE870B07ULL, 0x79BE667EF9DCBBACULL}},
        .gy = {{0x9C47D08FFB10D4B8ULL, 0xFD17B448A6855419ULL, 0x5DA4FBFC0E1108A8ULL, 0x483ADA7726A3C465ULL}},
        .n  = {{0xBFD25E8CD0364141ULL, 0xBAAEDCE6AF48A03BULL, 0xFFFFFFFFFFFFFFFEULL, 0xFFFFFFFFFFFFFFFFULL}}
    };
    rng_init();
    ECC_KeyPair bank_keys = ecdhe_generate_keypair(&curve);
    ECC_KeyPair bank_ecdsa_keys = ecdsa_generate_keypair(&curve);
    ECC_Point atm_pub_key;

    // Get ATM public key
    if (recv(client_fd, &atm_pub_key, sizeof(ECC_Point), MSG_WAITALL) <= 0) {
        printf("Failed to receive ATM public key.\n");
        close(client_fd);
        close(server_fd);
        return 1;
    }

    // Confirm ATM public key is on curve
    if (!ecc_is_on_curve(&curve, &atm_pub_key)) {
        printf("Security Error: Invalid ATM public key!\n");
        close(client_fd);
        close(server_fd);
        return 1;
    }

    // Send bank ECDSA public key to ATM
    if (send(client_fd, &bank_ecdsa_keys.public_key, sizeof(ECC_Point), 0) != sizeof(ECC_Point)) {
        perror("send ECDSA public key");
        close(client_fd);
        close(server_fd);
        return EXIT_FAILURE;
    }

    // Send bank ECDHE public key to ATM
    if (send(client_fd, &bank_keys.public_key, sizeof(ECC_Point), 0) != sizeof(ECC_Point)) {
        perror("send ECDHE public key");
        close(client_fd);
        close(server_fd);
        return 1;
    }

    // Hash handshake transcript: SHA256(atm_pub_key || bank_pub_key)
    uint8_t transcript[sizeof(ECC_Point) * 2];
    memcpy(transcript, &atm_pub_key, sizeof(ECC_Point));
    memcpy(transcript + sizeof(ECC_Point), &bank_keys.public_key, sizeof(ECC_Point));
    uint8_t hash_bytes[32];
    sha256(transcript, sizeof(transcript), hash_bytes);
    ECC_Int message_hash = ecc_int_from_bytes(hash_bytes);

    // Run ECDSA Sign
    ECDSA_Signature signature;
    if (!ecdsa_sign(&curve, &bank_ecdsa_keys.private_key, &message_hash, &signature.r, &signature.s)) {
        printf("Error: ECDSA signing failed.\n");
        free(buffer);
        close(client_fd);
        close(server_fd);
        return EXIT_FAILURE;
    }

    // Send ECDSA signature to ATM
    if (send(client_fd, &signature, sizeof(ECDSA_Signature), 0) != sizeof(ECDSA_Signature)) {
        perror("send signature");
        free(buffer);
        close(client_fd);
        close(server_fd);
        return EXIT_FAILURE;
    }

    // Get 256 bit shared secret: S = d_bank * Q_atm
    ECC_Point shared_secret;
    ecdhe_compute_shared_secret(&curve, &bank_keys.private_key, &atm_pub_key, &shared_secret);
    printf("Secure ECC + ECDSA + DES session established.\n");

    uint8_t mac_key[32];
    sha256((const uint8_t *)&shared_secret.x, sizeof(ECC_Int), mac_key);

    // Set amount of money contained in bank account
    double acctBalance = 1000.00;

    // Establish secure channel here

    while (1) {
        memset(buffer, 0, BUFFER_SIZE);

        ssize_t bytes_received = recv(client_fd, buffer, BUFFER_SIZE, 0);
        
        if (bytes_received <= 0) {
            printf("ATM disconnected.\n");

            break;
        }

        uint8_t received_mac[HMAC_SHA256_SIZE];

        if (recv(client_fd, received_mac, HMAC_SHA256_SIZE, 0) != HMAC_SHA256_SIZE) {
            printf("Failed to receive HMAC.\n");
            break;
        }

        // Decrypt incoming 1024 byte command using DES
        des_decrypt_buffer(buffer, BUFFER_SIZE, shared_secret.x.limb);

        int verify_result = hmac_sha256_verify(mac_key, sizeof(mac_key), (uint8_t *)buffer, BUFFER_SIZE, received_mac);

        if (verify_result == 0) {
            printf("Security Error: HMAC verification failed!\n");
            continue;
        }

        buffer[BUFFER_SIZE - 1] = '\0';

        int choice = 0;
        double amount = 0.0;
        char response[BUFFER_SIZE];
        memset(response, 0, BUFFER_SIZE);

        // Parse "<choice> <amount>" from buffer
        int parsed = sscanf(buffer, "%d %lf", &choice, &amount);

        // Deposit
        if (choice == 1) {
            if (parsed == 2 && amount > 0) {
                acctBalance += amount;
                snprintf(response, sizeof(response), "Deposited $%.2f. New balance: $%.2f", amount, acctBalance);
            } else {
                snprintf(response, sizeof(response), "Invalid deposit amount.");
            }
        } 
        // Withdraw
        else if (choice == 2) { 
            if (parsed == 2 && amount > 0) {
                if (amount <= acctBalance) {
                    acctBalance -= amount;
                    snprintf(response, sizeof(response), "Withdrew $%.2f. New balance: $%.2f", amount, acctBalance);
                } else {
                    snprintf(response, sizeof(response), "Insufficient funds. Balance: $%.2f", acctBalance);
                }
            } else {
                snprintf(response, sizeof(response), "Invalid withdrawal amount.");
            }
        } 
        // Check Balance
        else if (choice == 3) {
            snprintf(response, sizeof(response), "Current balance: $%.2f", acctBalance);
        }
        else {
            snprintf(response, sizeof(response), "Unknown command.");
        }

        printf("ATM: %s\n", buffer);

        uint8_t response_mac[HMAC_SHA256_SIZE];
        int mac_status = hmac_sha256(mac_key, sizeof(mac_key), (uint8_t *)response, BUFFER_SIZE, response_mac);

        if (mac_status == 0) {
            printf("Failed to calculate response HMAC.\n");
            break;
        }

        // Encrypt full 1024 byte response using DES and send
        des_encrypt_buffer(response, BUFFER_SIZE, shared_secret.x.limb);
        int send_value = send(client_fd, response, BUFFER_SIZE, 0);

        if (send_value < 0) {
            perror("send");

            break;
        }

        int send_mac_value = send(client_fd, response_mac, HMAC_SHA256_SIZE, 0);

        if (send_mac_value != HMAC_SHA256_SIZE) {
            perror("send response MAC");
            break;
        }
    }

    close(client_fd);
    close(server_fd);

    free(buffer);

    return EXIT_SUCCESS;
}
