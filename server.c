#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "platform.h"

#define PORT 8080
#define DATA_DIR "data"
#define BUFFER_SIZE 65536

static volatile int g_running = 1;
static os_socket_t* g_server_sock = NULL;

void on_shutdown(void* arg) {
    (void)arg;
    g_running = 0;
    if (g_server_sock) {
        os_socket_close(g_server_sock);
        g_server_sock = NULL;
    }
}

int send_file(os_socket_t* client, const char* filepath) {
    int64_t file_size = os_file_size(filepath);
    if (file_size < 0) return -1;

    FILE* f = fopen(filepath, "rb");
    if (!f) return -1;

    uint64_t size = (uint64_t)file_size;
    os_socket_send(client, &size, sizeof(size));

    char buffer[BUFFER_SIZE];
    uint64_t sent = 0;
    while (sent < (uint64_t)file_size) {
        size_t to_read = BUFFER_SIZE;
        if ((uint64_t)file_size - sent < BUFFER_SIZE) {
            to_read = (size_t)((uint64_t)file_size - sent);
        }
        size_t read = fread(buffer, 1, to_read, f);
        if (read == 0) break;

        int n = os_socket_send(client, buffer, read);
        if (n <= 0) break;
        sent += n;
    }

    fclose(f);
    return (sent == (uint64_t)file_size) ? 0 : -1;
}

void handle_http_request(os_socket_t* client, const char* request) {
    char path[256] = {0};
    sscanf(request, "GET %255s", path);

    printf("[HTTP] Request: %s\n", path);

    if (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0) {
        DIR* dir = opendir(DATA_DIR);
        if (!dir) {
            const char* error = "HTTP/1.1 500 Internal Server Error\r\nContent-Type: text/html\r\n\r\n<html><body><h1>Error</h1></body></html>";
            os_socket_send(client, error, strlen(error));
            return;
        }

        char html[65536] = {0};
        int pos = 0;
        pos += sprintf(html + pos, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
        pos += sprintf(html + pos, "<html><head><title>File List</title></head><body>");
        pos += sprintf(html + pos, "<h1>Files in /data</h1><ul>");

        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL) {
            if (entry->d_name[0] == '.') continue; 

            pos += sprintf(html + pos, "<li><a href=\"myprot://127.0.0.1:%d/%s/%s\">%s</a></li>",
                            PORT, DATA_DIR, entry->d_name, entry->d_name);
        }

        pos += sprintf(html + pos, "</ul></body></html>");
        closedir(dir);

        os_socket_send(client, html, pos);
        printf("[HTTP] Sent file list\n");
    } else {
        char filepath[512];
        snprintf(filepath, sizeof(filepath), ".%s", path);

        struct stat st;
        if (stat(filepath, &st) != 0 || !S_ISREG(st.st_mode)) {
            const char* error = "HTTP/1.1 404 Not Found\r\nContent-Type: text/html\r\n\r\n<html><body><h1>File not found</h1></body></html>";
            os_socket_send(client, error, strlen(error));
            return;
        }

        FILE* f = fopen(filepath, "rb");
        if (!f) {
            const char* error = "HTTP/1.1 500 Internal Server Error\r\nContent-Type: text/html\r\n\r\n<html><body><h1>Error</h1></body></html>";
            os_socket_send(client, error, strlen(error));
            return;
        }

        char headers[512];
        int hlen = sprintf(headers, "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %lld\r\n\r\n", (long long)st.st_size);
        os_socket_send(client, headers, hlen);

        char buffer[BUFFER_SIZE];
        long sent = 0;
        while (sent < st.st_size) {
            size_t to_read = BUFFER_SIZE;
            if (st.st_size - sent < (long)to_read) {
                to_read = (size_t)(st.st_size - sent);
            }
            size_t read = fread(buffer, 1, to_read, f);
            if (read == 0) break;

            int n = os_socket_send(client, buffer, read);
            if (n <= 0) break;
            sent += n;
        }

        fclose(f);
        printf("[HTTP] Sent file: %s (%lld bytes)\n", filepath, (long long)st.st_size);
    }
}

void handle_myprot_request(os_socket_t* client, const char* request) {
    const char* path_start = strstr(request, "://");
    if (!path_start) return;
    path_start += 3;

    const char* slash = strchr(path_start, '/');
    if (!slash) return;

    char filepath[512];
    snprintf(filepath, sizeof(filepath), ".%s", slash);

    printf("[MYPROT] Request: %s\n", filepath);

    struct stat st;
    if (stat(filepath, &st) != 0 || !S_ISREG(st.st_mode)) {
        uint64_t error_code = 0xFFFFFFFFFFFFFFFF;
        os_socket_send(client, &error_code, sizeof(error_code));
        return;
    }

    if (send_file(client, filepath) == 0) {
        printf("[MYPROT] Sent file: %s (%lld bytes)\n", filepath, (long long)st.st_size);
    } else {
        printf("[MYPROT] Error sending file: %s\n", filepath);
    }
}

void handle_client(void* arg) {
    os_socket_t* client = (os_socket_t*)arg;

    char buffer[4096] = {0};
    int n = os_socket_recv(client, buffer, sizeof(buffer) - 1);

    if (n > 0) {
        buffer[n] = '\0';
        printf("[SERVER] Received: %s\n", buffer);

        if (strncmp(buffer, "GET ", 4) == 0) {
            handle_http_request(client, buffer);
        } else if (strncmp(buffer, "myprot://", 9) == 0) {
            handle_myprot_request(client, buffer);
        } else {
            printf("[SERVER] Unknown protocol\n");
        }
    }

    os_socket_close(client);
    printf("[SERVER] Client disconnected\n");
}

int main(int argc, char* argv[]) {
    int port = PORT;
    if (argc >= 2) {
        port = atoi(argv[1]);
    }

    os_set_shutdown_handler(on_shutdown, NULL);

    printf("[SERVER] Starting server on port %d\n", port);
    printf("[SERVER] Data directory: %s\n", DATA_DIR);
    printf("[SERVER] Press Ctrl+C to stop\n");

    os_socket_t* server = os_socket_create();
    g_server_sock = server;
    if (!server) {
        fprintf(stderr, "[SERVER] Error creating socket\n");
        return 1;
    }

    if (os_socket_bind(server, "127.0.0.1", port) != 0) {
        fprintf(stderr, "[SERVER] Error binding to port %d\n", port);
        os_socket_close(server);
        return 1;
    }

    if (os_socket_listen(server, 10) != 0) {
        fprintf(stderr, "[SERVER] Error listening\n");
        os_socket_close(server);
        return 1;
    }

    printf("[SERVER] Server started\n");

    while (g_running) {
        os_socket_t* client = os_socket_accept(server);
        if (!client) {
            if (!g_running) break;
            continue;
        }

        printf("[SERVER] Client connected\n");

        os_thread_t* thread = os_thread_create(handle_client, client);
        if (thread) {
            os_thread_detach(thread);
        } else {
            os_socket_close(client);
        }
    }

    printf("\n[SERVER] Shutting down\n");
    if (g_server_sock) {
        os_socket_close(g_server_sock);
        g_server_sock = NULL;
    }
    return 0;
}