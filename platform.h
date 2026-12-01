#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_port os_port_t;
os_port_t* os_port_open(const char* path, int baudrate, int is_writer);

int os_port_read_line(os_port_t* port, char* buf, size_t buf_size);
int os_port_write_line(os_port_t* port, const char* buf);
void os_port_close(os_port_t* port);

void os_sleep_ms(uint32_t ms);
void os_get_time_string(char* buf, size_t buf_size);
uint64_t os_get_timestamp(void);

void os_set_shutdown_handler(void (*callback)(void*), void* user_data);

#ifdef __cplusplus
}
#endif
#endif