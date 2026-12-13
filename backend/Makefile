CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -g
LDFLAGS = -pthread

all: server client

server: TCP_Server/server.c
	$(CC) $(CFLAGS) -o server TCP_Server/server.c $(LDFLAGS)

client: TCP_Client/client.c
	$(CC) $(CFLAGS) -o client TCP_Client/client.c

clean:
	rm -f server client

.PHONY: all clean