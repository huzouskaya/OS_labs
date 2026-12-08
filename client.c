#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "platform.h"

#define BUFFER_SIZE 65536
#define DEFAULT_PORT 8080

int parse_url(const char* url, char* host, int* port, char* path) {
    if (strncmp(url, "myprot://", 9) != 0) {
        fprintf(stderr, "[CLIENT] Invalid protocol (expected myprot://)\n");
        return -1;
    }

    const char* host_start = url + 9;
    const char* path_start = strchr(host_start, '/');
    if (!path_start) {
        fprintf(stderr, "[CLIENT] No path in URL\n");
        return -1;
    }

    const char* colon = strchr(host_start, ':');
    
    if (colon && colon < path_start) {
        size_t host_len = colon - host_start;
        if (host_len >= 256) host_len = 255;
        strncpy(host, host_start, host_len);
        host[host_len] = '\0';
        *port = atoi(colon + 1);
    } else {
        size_t host_len = path_start - host_start;
        if (host_len >= 256) host_len = 255;
        strncpy(host, host_start, host_len);
        host[host_len] = '\0';
        *port = DEFAULT_PORT;
    }

    strncpy(path, path_start, 511);
    path[511] = '\0';

    return 0;
}

void get_filename(const char* path, char* filename, size_t size) {
    const char* last_slash = strrchr(path, '/');
    const char* name = last_slash ? last_slash + 1 : path;
    strncpy(filename, name, size - 1);
    filename[size - 1] = '\0';
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Usage: %s <myprot_url>\n", argv[0]);
        printf("Example: %s myprot://127.0.0.1:8080/data/test.txt\n", argv[0]);
        return 1;
    }

    char host[256] = {0};
    int port = DEFAULT_PORT;
    char path[512] = {0};

    if (parse_url(argv[1], host, &port, path) != 0) {
        return 1;
    }

    char filename[256];
    get_filename(path, filename, sizeof(filename));

    printf("[CLIENT] Connecting to %s:%d\n", host, port);
    printf("[CLIENT] Requesting: %s\n", path);
    printf("[CLIENT] Saving as: %s\n", filename);

    os_socket_t* sock = os_socket_create();
    if (!sock) {
        fprintf(stderr, "[CLIENT] Error creating socket\n");
        return 1;
    }

    if (os_socket_connect(sock, host, port) != 0) {
        fprintf(stderr, "[CLIENT] Connection failed\n");
        os_socket_close(sock);
        return 1;
    }

    os_socket_send(sock, argv[1], strlen(argv[1]));

    uint64_t file_size = 0;
    int received = 0;
    while (received < 8) {
        int n = os_socket_recv(sock, ((char*)&file_size) + received, 8 - received);
        if (n <= 0) {
            fprintf(stderr, "[CLIENT] Connection closed while reading header\n");
            os_socket_close(sock);
            return 1;
        }
        received += n;
    }

    if (file_size == 0xFFFFFFFFFFFFFFFF) {
        fprintf(stderr, "[CLIENT] File not found on server\n");
        os_socket_close(sock);
        return 1;
    }

    printf("[CLIENT] File size: %lld bytes\n", (long long)file_size);

    FILE* f = fopen(filename, "wb");
    if (!f) {
        fprintf(stderr, "[CLIENT] Error creating local file\n");
        os_socket_close(sock);
        return 1;
    }

    char buffer[BUFFER_SIZE];
    uint64_t total_received = 0;

    while (total_received < file_size) {
        size_t to_read = BUFFER_SIZE;
        if (file_size - total_received < BUFFER_SIZE) {
            to_read = (size_t)(file_size - total_received);
        }

        int n = os_socket_recv(sock, buffer, to_read);
        if (n <= 0) break;

        fwrite(buffer, 1, n, f);
        total_received += n;

        printf("\r[CLIENT] Downloaded: %lld / %lld bytes (%.1f%%)", 
                (long long)total_received, 
                (long long)file_size, 
                (double)total_received / file_size * 100.0);
    }
    printf("\n");

    fclose(f);
    os_socket_close(sock);

    printf("[CLIENT] Download complete!\n");
    return 0;
}