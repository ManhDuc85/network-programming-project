CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -g
LDFLAGS = -pthread

all: server client.so

server: TCP_Server/server.c
	$(CC) $(CFLAGS) -o server TCP_Server/server.c $(LDFLAGS)

client.so: TCP_Client/client.c
	$(CC) $(CFLAGS) -shared -fPIC -o client.so TCP_Client/client.c $(LDFLAGS)

clean:
	rm -f server client.so

.PHONY: all clean