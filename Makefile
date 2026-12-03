CC = gcc
CFLAGS = -g

all: client server

# ATM Client
client: atm.c
	$(CC) $(CFLAGS) atm.c ecc.c rng.c ecdhe.c ecdsa.c sha256.c hmac.c des_core.c des_tables.c -o client

# Bank Server
server: bank.c
	$(CC) $(CFLAGS) bank.c ecc.c rng.c ecdhe.c ecdsa.c sha256.c hmac.c des_core.c des_tables.c -o server

clean:
	rm -f client server
