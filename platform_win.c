#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "platform.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

struct os_socket {
    SOCKET sock;
};

struct os_thread {
    HANDLE handle;
};

static int g_winsock_initialized = 0;

static void ensure_winsock(void) {
    if (!g_winsock_initialized) {
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
        g_winsock_initialized = 1;
    }
}

os_socket_t* os_socket_create(void) {
    ensure_winsock();
    os_socket_t* s = malloc(sizeof(os_socket_t));
    if (!s) return NULL;
    s->sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s->sock == INVALID_SOCKET) {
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
    return bind(sock->sock, (struct sockaddr*)&addr, sizeof(addr)) == 0 ? 0 : -1;
}

int os_socket_listen(os_socket_t* sock, int backlog) {
    return listen(sock->sock, backlog) == 0 ? 0 : -1;
}

os_socket_t* os_socket_accept(os_socket_t* sock) {
    struct sockaddr_in client_addr;
    int addr_len = sizeof(client_addr);
    SOCKET client = accept(sock->sock, (struct sockaddr*)&client_addr, &addr_len);
    if (client == INVALID_SOCKET) return NULL;
    os_socket_t* s = malloc(sizeof(os_socket_t));
    if (!s) {
        closesocket(client);
        return NULL;
    }
    s->sock = client;
    return s;
}

int os_socket_connect(os_socket_t* sock, const char* host, int port) {
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, host, &addr.sin_addr);
    return connect(sock->sock, (struct sockaddr*)&addr, sizeof(addr)) == 0 ? 0 : -1;
}

int os_socket_send(os_socket_t* sock, const void* buf, size_t len) {
    return (int)send(sock->sock, (const char*)buf, (int)len, 0);
}

int os_socket_recv(os_socket_t* sock, void* buf, size_t len) {
    return (int)recv(sock->sock, (char*)buf, (int)len, 0);
}

void os_socket_close(os_socket_t* sock) {
    if (sock) {
        if (sock->sock != INVALID_SOCKET) closesocket(sock->sock);
        free(sock);
    }
}

os_thread_t* os_thread_create(void (*func)(void*), void* arg) {
    os_thread_t* t = malloc(sizeof(os_thread_t));
    if (!t) return NULL;
    t->handle = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)(uintptr_t)func, arg, 0, NULL);
    if (!t->handle) {
        free(t);
        return NULL;
    }
    return t;
}

void os_thread_join(os_thread_t* thread) {
    if (thread && thread->handle) {
        WaitForSingleObject(thread->handle, INFINITE);
    }
}

void os_thread_destroy(os_thread_t* thread) {
    if (thread) {
        if (thread->handle) CloseHandle(thread->handle);
        free(thread);
    }
}

void os_thread_detach(os_thread_t* thread) {
    if (thread && thread->handle) {
        CloseHandle(thread->handle);
        thread->handle = NULL;
    }
}

void os_sleep_ms(uint32_t ms) {
    Sleep(ms);
}

static void (*g_shutdown_cb)(void*) = NULL;
static void* g_shutdown_arg = NULL;

BOOL WINAPI win_ctrl_handler(DWORD event) {
    if (event == CTRL_C_EVENT || event == CTRL_CLOSE_EVENT) {
        if (g_shutdown_cb) g_shutdown_cb(g_shutdown_arg);
        return TRUE;
    }
    return FALSE;
}

void os_set_shutdown_handler(void (*callback)(void*), void* user_data) {
    g_shutdown_cb = callback;
    g_shutdown_arg = user_data;
    SetConsoleCtrlHandler(win_ctrl_handler, TRUE);
}

int os_get_exe_dir(char* buf, size_t buf_size) {
    char exe_path[512];
    DWORD len = GetModuleFileNameA(NULL, exe_path, sizeof(exe_path));
    if (len == 0 || len >= sizeof(exe_path)) return -1;
    
    char* last_slash = strrchr(exe_path, '\\');
    if (last_slash) {
        *(last_slash + 1) = '\0';
    } else {
        strcpy(exe_path, ".\\");
    }
    
    if (strlen(exe_path) >= buf_size) return -1;
    strcpy(buf, exe_path);
    return 0;
}

int64_t os_file_size(const char* filepath) {
    FILE* f = fopen(filepath, "rb");
    if (!f) return -1;
    
    if (_fseeki64(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    
    int64_t size = _ftelli64(f);
    fclose(f);
    return size;
}