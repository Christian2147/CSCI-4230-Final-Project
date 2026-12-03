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

    int client_socket = socket(AF_INET, SOCK_STREAM, 0);

    if (client_socket < 0) {
        perror("socket");
        free(buffer);

        return EXIT_FAILURE;
    }

    struct sockaddr_in server_address;
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(PORT);

    // Use localhost (127.0.0.1) as the server IP address
    // This whole thing will just be running locally for now
    int address_result = inet_pton(AF_INET, "127.0.0.1", &server_address.sin_addr);

    if (address_result <= 0) {
        perror("inet_pton");
        free(buffer);
        close(client_socket);

        return EXIT_FAILURE;
    }

    int connect_result = connect(client_socket, (struct sockaddr *)&server_address, sizeof(server_address));

    if (connect_result < 0) {
        perror("connect");
        free(buffer);
        close(client_socket);

        return EXIT_FAILURE;
    }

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
    ECC_KeyPair atm_keys = ecdhe_generate_keypair(&curve);
    ECC_Point bank_ecdsa_pub_key;
    ECC_Point bank_pub_key;

    // Send ATM public key to bank
    if (send(client_socket, &atm_keys.public_key, sizeof(ECC_Point), 0) != sizeof(ECC_Point)) {
        perror("send public key");
        close(client_socket);
        return 1;
    }

    // Recieve ECDSA public key first
    if (recv(client_socket, &bank_ecdsa_pub_key, sizeof(ECC_Point), 0) <= 0) {
        printf("Failed to receive Bank ECDSA public key.\n");
        free(buffer);
        close(client_socket);
        return EXIT_FAILURE;
    }

    // Validate ECDSA public key
    if (!ecc_is_on_curve(&curve, &bank_ecdsa_pub_key)) {
        printf("Security Error: Bank ECDSA public key is not on the curve!\n");
        free(buffer);
        close(client_socket);
        return EXIT_FAILURE;
    }

    // Get Bank public key
    if (recv(client_socket, &bank_pub_key, sizeof(ECC_Point), MSG_WAITALL) <= 0) {
        printf("Failed to receive Bank public key.\n");
        free(buffer);
        close(client_socket);
        return 1;
    }

    // Validate bank public key is on curve
    if (!ecc_is_on_curve(&curve, &bank_pub_key)) {
        printf("Security Error: Bank public key is not on the curve!\n");
        close(client_socket);
        return 1;
    }

    // Get bank ECDSA signature
    ECDSA_Signature signature;
    if (recv(client_socket, &signature, sizeof(ECDSA_Signature), MSG_WAITALL) <= 0) {
        printf("Failed to receive Bank ECDSA signature.\n");
        free(buffer);
        close(client_socket);
        return EXIT_FAILURE;
    }

    // Hash handshake transcript: SHA256(atm_pub_key || bank_pub_key)
    uint8_t transcript[sizeof(ECC_Point) * 2];
    memcpy(transcript, &atm_keys.public_key, sizeof(ECC_Point));
    memcpy(transcript + sizeof(ECC_Point), &bank_pub_key, sizeof(ECC_Point));
    uint8_t hash_bytes[32];
    sha256(transcript, sizeof(transcript), hash_bytes);
    ECC_Int message_hash = ecc_int_from_bytes(hash_bytes);

    // Confirm signature using bank public key
    if (!ecdsa_verify(&curve, &bank_ecdsa_pub_key, &message_hash, &signature.r, &signature.s)) {
        printf("Security Error: Bank ECDSA signature verification failed!\n");
        free(buffer);
        close(client_socket);
        return EXIT_FAILURE;
    }

    // Get shared secret: S = d_atm * Q_bank
    ECC_Point shared_secret;
    ecdhe_compute_shared_secret(&curve, &atm_keys.private_key, &bank_pub_key, &shared_secret);  

    uint8_t mac_key[32];
    sha256((const uint8_t *)&shared_secret.x, sizeof(ECC_Int), mac_key);

    printf("Connected to bank! (ECDSA signature verified)\n");

    char amount_str[64];

    while(1) {
        // for now just exchange messages:
        printf("\nDo Something:\n1. Deposit\n2. Withdraw\n3. Check Balance\n4. Quit\n\n");

        char* value = fgets(buffer, BUFFER_SIZE, stdin);

        if (value == NULL) {
            perror("fgets");
            
            break;
        }

        *(buffer + strcspn(buffer, "\n")) = '\0';

        if (strcmp(buffer, "4") == 0){
            break;
        }

        if (strcmp(buffer, "1") == 0 || strcmp(buffer, "2") == 0) {
            printf("Enter amount: $");
            if (fgets(amount_str, sizeof(amount_str), stdin) == NULL) {
                perror("fgets");
                break;
            }
            *(amount_str + strcspn(amount_str, "\n")) = '\0';

            // Buffer structured as "1 100.50" or "2 50.00"
            char temp[BUFFER_SIZE];
            memset(temp, 0, BUFFER_SIZE);
            snprintf(temp, sizeof(temp), "%s %s", buffer, amount_str);
            memcpy(buffer, temp, BUFFER_SIZE);
        } 
        else if (strcmp(buffer, "3") != 0) {
            printf("Invalid choice. Please enter 1, 2, 3, or 4.\n");
            continue;
        }

        uint8_t mac[HMAC_SHA256_SIZE];
        int mac_status = hmac_sha256(mac_key, sizeof(mac_key), (uint8_t *)buffer, BUFFER_SIZE, mac);

        if (mac_status == 0) {
            printf("Failed to calculate HMAC.\n");
            break;
        }
        
        // Encrypt the full buffer using DES and the ECC shared secret
        des_encrypt_buffer(buffer, BUFFER_SIZE, shared_secret.x.limb);

        // Send encrypted data
        int send_value = send(client_socket, buffer, BUFFER_SIZE, 0);

        if (send_value < 0) {
            perror("send");

            break;
        }

        // Send MAC
        int send_mac_value = send(client_socket, mac, HMAC_SHA256_SIZE, 0);

        if (send_mac_value < 0) {
            perror("send mac");

            break;
        }

        // Recieve bank response
        memset(buffer, 0, BUFFER_SIZE);

        ssize_t bytes_received = recv(client_socket, buffer, BUFFER_SIZE, 0);

        if (bytes_received <= 0) {
            printf("Bank disconnected.\n");

            break;
        }

        uint8_t received_mac[HMAC_SHA256_SIZE];

        if (recv(client_socket, received_mac, HMAC_SHA256_SIZE, 0) != HMAC_SHA256_SIZE) {
            printf("Failed to receive bank response HMAC.\n");
            break;
        }

        // Decrypt the full 1024 byte buffer
        des_decrypt_buffer(buffer, BUFFER_SIZE, shared_secret.x.limb);

        int verify_result = hmac_sha256_verify(mac_key, sizeof(mac_key), (uint8_t *)buffer, BUFFER_SIZE, received_mac);

        if (verify_result == 0) {
            printf("Security Error: Bank response HMAC verification failed!\n");
            break;
        }

        buffer[BUFFER_SIZE - 1] = '\0';

        printf("Bank: %s\n", buffer);
    }

    close(client_socket);
    free(buffer);

    return EXIT_SUCCESS;
}
