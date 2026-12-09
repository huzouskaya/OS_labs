#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_socket os_socket_t;
os_socket_t* os_socket_create(void);
int os_socket_bind(os_socket_t* sock, const char* host, int port);
int os_socket_listen(os_socket_t* sock, int backlog);
os_socket_t* os_socket_accept(os_socket_t* sock);
int os_socket_connect(os_socket_t* sock, const char* host, int port);
int os_socket_send(os_socket_t* sock, const void* buf, size_t len);
int os_socket_recv(os_socket_t* sock, void* buf, size_t len);
void os_socket_close(os_socket_t* sock);

typedef struct os_thread os_thread_t;
os_thread_t* os_thread_create(void (*func)(void*), void* arg);
void os_thread_join(os_thread_t* thread);
void os_thread_destroy(os_thread_t* thread);
void os_thread_detach(os_thread_t* thread);

void os_sleep_ms(uint32_t ms);

void os_set_shutdown_handler(void (*callback)(void*), void* user_data);

int os_get_exe_dir(char* buf, size_t buf_size);

int64_t os_file_size(const char* filepath);

#ifdef __cplusplus
}
#endif
#endif