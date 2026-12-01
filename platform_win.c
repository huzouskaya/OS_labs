#include "platform.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct os_port {
    HANDLE handle;
    int is_serial;

    char file_buffer[4096];
    DWORD file_buffer_pos;
    DWORD file_buffer_size;
    int file_eof;
};

os_port_t* os_port_open(const char* path, int baudrate, int is_writer) {
    os_port_t* p = malloc(sizeof(os_port_t));
    if (!p) return NULL;
    
    p->is_serial = 0;
    
    if (strstr(path, "COM") != NULL || strstr(path, "\\\\.\\") != NULL) {
        if (strstr(path, "pipe") != NULL) {
            // Named Pipe
            p->is_serial = 1;
            
            if (is_writer) {
                p->handle = CreateNamedPipeA(
                    path,
                    PIPE_ACCESS_OUTBOUND,
                    PIPE_TYPE_BYTE | PIPE_WAIT,
                    1,  // max instances
                    4096,  // output buffer
                    0,  // input buffer
                    0,  // timeout
                    NULL
                );
                
                if (p->handle == INVALID_HANDLE_VALUE) {
                    free(p);
                    return NULL;
                }
                
                printf("[SIM] Waiting for client connection...\n");
                ConnectNamedPipe(p->handle, NULL);
                
            } else {
                p->handle = CreateFileA(
                    path,
                    GENERIC_READ,
                    0,
                    NULL,
                    OPEN_EXISTING,
                    0,
                    NULL
                );
                
                if (p->handle == INVALID_HANDLE_VALUE) {
                    free(p);
                    return NULL;
                }
            }
            
        } else {
            p->is_serial = 1;
            
            char full_path[64];
            if (strstr(path, "\\\\.\\") == NULL) {
                snprintf(full_path, sizeof(full_path), "\\\\.\\%s", path);
            } else {
                strncpy(full_path, path, sizeof(full_path));
            }
            
            p->handle = CreateFileA(full_path,
                GENERIC_READ | GENERIC_WRITE,
                0,
                NULL,
                OPEN_EXISTING,
                0,
                NULL);
            
            if (p->handle == INVALID_HANDLE_VALUE) {
                free(p);
                return NULL;
            }
            
            DCB dcb = {0};
            dcb.DCBlength = sizeof(dcb);
            GetCommState(p->handle, &dcb);
            dcb.BaudRate = baudrate;
            dcb.ByteSize = 8;
            dcb.StopBits = ONESTOPBIT;
            dcb.Parity = NOPARITY;
            SetCommState(p->handle, &dcb);
            
            COMMTIMEOUTS timeouts = {0};
            timeouts.ReadIntervalTimeout = MAXDWORD;
            timeouts.ReadTotalTimeoutConstant = 100;
            SetCommTimeouts(p->handle, &timeouts);
        }
        
    } else {
        p->handle = CreateFileA(path,
            is_writer ? GENERIC_WRITE : GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            NULL,
            OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            NULL);
        
        if (p->handle == INVALID_HANDLE_VALUE) {
            free(p);
            return NULL;
        }
    }
    
    return p;
}

int os_port_write_line(os_port_t* port, const char* buf) {
    if (!port || !port->handle) return -1;
    
    DWORD written;
    if (WriteFile(port->handle, buf, (DWORD)strlen(buf), &written, NULL)) {
        return (int)written;
    }
    return -1;
}

int os_port_read_line(os_port_t* port, char* buf, size_t buf_size) {
    if (!port || !port->handle) return -1;
    
    if (port->is_serial) {
        size_t pos = 0;
        while (pos < buf_size - 1) {
            char c;
            DWORD read;
            if (ReadFile(port->handle, &c, 1, &read, NULL) && read > 0) {
                buf[pos++] = c;
                if (c == '\n') break;
            } else {
                break;
            }
        }
        buf[pos] = '\0';
        return (pos > 0) ? (int)pos : -1;
    } else {
        size_t pos = 0;
        
        while (pos < buf_size - 1) {
            if (port->file_buffer_pos >= port->file_buffer_size) {
                if (port->file_eof) break;
                
                if (!ReadFile(port->handle, port->file_buffer, 
                                sizeof(port->file_buffer) - 1, 
                                &port->file_buffer_size, NULL) || 
                    port->file_buffer_size == 0) {
                    port->file_eof = 1;
                    break;
                }
                port->file_buffer_pos = 0;
            }
            
            char c = port->file_buffer[port->file_buffer_pos++];
            buf[pos++] = c;
            
            if (c == '\n') break;
        }
        
        buf[pos] = '\0';
        
        while (pos > 0 && (buf[pos - 1] == '\n' || buf[pos - 1] == '\r')) {
            buf[--pos] = '\0';
        }
        
        return (pos > 0) ? (int)pos : -1;
    }
}

void os_port_close(os_port_t* port) {
    if (port) {
        if (port->handle) CloseHandle(port->handle);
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