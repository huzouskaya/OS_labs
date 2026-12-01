#include "platform.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct os_port { FILE* file; };

os_port_t* os_port_open(const char* path, int is_writer) {
    os_port_t* p = malloc(sizeof(os_port_t));
    if (!p) return NULL;
    p->file = fopen(path, is_writer ? "a" : "r");
    if (!p->file) { free(p); return NULL; }
    return p;
}

int os_port_write_line(os_port_t* port, const char* buf) {
    if (!port || !port->file) return -1;
    int len = (int)strlen(buf);
    int written = (int)fwrite(buf, 1, len, port->file);
    fflush(port->file); 
    return written;
}

int os_port_read_line(os_port_t* port, char* buf, size_t buf_size) {
    if (!port || !port->file) return -1;
    if (fgets(buf, (int)buf_size, port->file) == NULL) return -1;
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
    return (int)strlen(buf);
}

void os_port_close(os_port_t* port) {
    if (port) {
        if (port->file) fclose(port->file);
        free(port);
    }
}

void os_sleep_ms(uint32_t ms) { Sleep(ms); }

void os_get_time_string(char* buf, size_t buf_size) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    snprintf(buf, buf_size, "%04d-%02d-%02d %02d:%02d:%02d",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}

uint64_t os_get_timestamp(void) {
    return (uint64_t)time(NULL);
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