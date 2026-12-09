#define _POSIX_C_SOURCE 199309L
#include "platform.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>

struct os_socket {
    int fd;
};

struct os_thread {
    pthread_t thread;
};

os_socket_t* os_socket_create(void) {
    os_socket_t* s = malloc(sizeof(os_socket_t));
    if (!s) return NULL;
    s->fd = socket(AF_INET, SOCK_STREAM, 0);
    if (s->fd < 0) {
        free(s);
        return NULL;
    }
    return s;
}

int os_socket_bind(os_socket_t* sock, const char* host, int port) {
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, host, &addr.sin_addr);
    return bind(sock->fd, (struct sockaddr*)&addr, sizeof(addr)) == 0 ? 0 : -1;
}

int os_socket_listen(os_socket_t* sock, int backlog) {
    return listen(sock->fd, backlog) == 0 ? 0 : -1;
}

os_socket_t* os_socket_accept(os_socket_t* sock) {
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);
    int client = accept(sock->fd, (struct sockaddr*)&client_addr, &addr_len);
    if (client < 0) return NULL;
    os_socket_t* s = malloc(sizeof(os_socket_t));
    if (!s) {
        close(client);
        return NULL;
    }
    s->fd = client;
    return s;
}

int os_socket_connect(os_socket_t* sock, const char* host, int port) {
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, host, &addr.sin_addr);
    return connect(sock->fd, (struct sockaddr*)&addr, sizeof(addr)) == 0 ? 0 : -1;
}

int os_socket_send(os_socket_t* sock, const void* buf, size_t len) {
    return (int)send(sock->fd, buf, len, 0);
}

int os_socket_recv(os_socket_t* sock, void* buf, size_t len) {
    return (int)recv(sock->fd, buf, len, 0);
}

void os_socket_close(os_socket_t* sock) {
    if (sock) {
        if (sock->fd >= 0) close(sock->fd);
        free(sock);
    }
}

os_thread_t* os_thread_create(void (*func)(void*), void* arg) {
    os_thread_t* t = malloc(sizeof(os_thread_t));
    if (!t) return NULL;
    if (pthread_create(&t->thread, NULL, (void*(*)(void*))(uintptr_t)func, arg) != 0) {
        free(t);
        return NULL;
    }
    return t;
}

void os_thread_join(os_thread_t* thread) {
    if (thread) {
        pthread_join(thread->thread, NULL);
    }
}

void os_thread_destroy(os_thread_t* thread) {
    free(thread);
}

void os_thread_detach(os_thread_t* thread) {
    if (thread) {
        pthread_detach(thread->thread);
    }
}

void os_sleep_ms(uint32_t ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static void (*g_shutdown_cb)(void*) = NULL;
static void* g_shutdown_arg = NULL;

void posix_signal_handler(int sig) {
    (void)sig;
    if (g_shutdown_cb) g_shutdown_cb(g_shutdown_arg);
}

void os_set_shutdown_handler(void (*callback)(void*), void* user_data) {
    g_shutdown_cb = callback;
    g_shutdown_arg = user_data;
    signal(SIGINT, posix_signal_handler);
    signal(SIGTERM, posix_signal_handler);
}

int os_get_exe_dir(char* buf, size_t buf_size) {
    char exe_path[512];
    ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
    if (len < 0) {
        strcpy(exe_path, "./");
    } else {
        exe_path[len] = '\0';
        char* last_slash = strrchr(exe_path, '/');
        if (last_slash) {
            *(last_slash + 1) = '\0';
        } else {
            strcpy(exe_path, "./");
        }
    }
    
    if (strlen(exe_path) >= buf_size) return -1;
    strcpy(buf, exe_path);
    return 0;
}

int64_t os_file_size(const char* filepath) {
    FILE* f = fopen(filepath, "rb");
    if (!f) return -1;
    
    if (fseeko(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    
    int64_t size = ftello(f);
    fclose(f);
    return size;
}