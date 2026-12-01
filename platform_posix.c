#define _POSIX_C_SOURCE 200809L

#include <time.h>
#include <errno.h>
#include <stdio.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <sys/time.h>
#include <sys/stat.h>
#include "platform.h"

struct os_port {
    int fd;
    int is_serial;
    char buffer[4096];
    int buffer_pos;
    int buffer_size;
};

static speed_t get_baudrate(int baud) {
    switch (baud) {
        case 9600:   return B9600;
        case 19200:  return B19200;
        case 38400:  return B38400;
        case 57600:  return B57600;
        case 115200: return B115200;
        default:     return B9600;
    }
}

os_port_t* os_port_open(const char* path, int baudrate, int is_writer) {
    os_port_t* p = malloc(sizeof(os_port_t));
    if (!p) return NULL;

    p->buffer_pos = 0;
    p->buffer_size = 0;

    if (strncmp(path, "/dev/tty", 8) == 0) {
        p->is_serial = 1;

        int flags = O_RDWR | O_NOCTTY;
        if (!is_writer) {
            flags |= O_NONBLOCK;
        }

        p->fd = open(path, flags);
        if (p->fd < 0) {
            free(p);
            return NULL;
        }

        struct termios tty;
        memset(&tty, 0, sizeof(tty));
        if (tcgetattr(p->fd, &tty) != 0) {
            close(p->fd);
            free(p);
            return NULL;
        }

        cfsetispeed(&tty, get_baudrate(baudrate));
        cfsetospeed(&tty, get_baudrate(baudrate));

        tty.c_cflag &= ~PARENB;
        tty.c_cflag &= ~CSTOPB;
        tty.c_cflag &= ~CSIZE;
        tty.c_cflag |= CS8;
        #ifdef CRTSCTS
            tty.c_cflag &= ~CRTSCTS;
        #endif
        tty.c_cflag |= CREAD | CLOCAL;

        tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
        tty.c_iflag &= ~(IXON | IXOFF | IXANY);
        tty.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL);
        tty.c_oflag &= ~OPOST;

        tty.c_cc[VMIN] = 0;
        tty.c_cc[VTIME] = 10;

        if (tcsetattr(p->fd, TCSANOW, &tty) != 0) {
            close(p->fd);
            free(p);
            return NULL;
        }

    } else {
        p->is_serial = 0;

        int flags;
        if (is_writer) {
            flags = O_WRONLY | O_CREAT | O_APPEND;
        } else {
            flags = O_RDONLY | O_NONBLOCK;
        }

        p->fd = open(path, flags, 0666);
        if (p->fd < 0) {
            free(p);
            return NULL;
        }
    }

    return p;
}

int os_port_write_line(os_port_t* port, const char* buf) {
    if (!port || port->fd < 0) return -1;

    size_t len = strlen(buf);
    ssize_t written = write(port->fd, buf, len);
    if (written < 0) return -1;

    return (int)written;
}

int os_port_read_line(os_port_t* port, char* buf, size_t buf_size) {
    if (!port || port->fd < 0) return -1;

    if (port->is_serial) {
        size_t pos = 0;
        while (pos < buf_size - 1) {
            char c;
            ssize_t n = read(port->fd, &c, 1);
            if (n > 0) {
                buf[pos++] = c;
                if (c == '\n') break;
            } else if (n == 0) {
                break;
            } else {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    struct timespec ts;
                    ts.tv_sec = 0;
                    ts.tv_nsec = 10000000;
                    nanosleep(&ts, NULL);
                    continue;
                }
                break;
            }
        }
        buf[pos] = '\0';
        return (pos > 0) ? (int)pos : -1;
    } else {
        size_t pos = 0;

        while (pos < buf_size - 1) {
            if (port->buffer_pos >= port->buffer_size) {
                ssize_t n = read(port->fd, port->buffer, sizeof(port->buffer) - 1);
                if (n <= 0) break;
                port->buffer_size = (int)n;
                port->buffer_pos = 0;
            }

            char c = port->buffer[port->buffer_pos++];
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
        if (port->fd >= 0) close(port->fd);
        free(port);
    }
}

void os_sleep_ms(uint32_t ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000;
    nanosleep(&ts, NULL);
}

void os_get_time_string(char* buf, size_t buf_size) {
    struct timeval tv;
    gettimeofday(&tv, NULL);

    struct tm* tm_info = localtime(&tv.tv_sec);
    strftime(buf, buf_size, "%Y-%m-%d %H:%M:%S", tm_info);
}

uint64_t os_get_timestamp(void) {
    return (uint64_t)time(NULL);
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
    signal(SIGPIPE, SIG_IGN);
}