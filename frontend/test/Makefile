CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -g
LDFLAGS = -pthread

all: client

client: TCP_Client/client.c
	$(CC) $(CFLAGS) -o client TCP_Client/client.c 
clean:
	rm -f client

.PHONY: all clean