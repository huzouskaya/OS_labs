#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include "platform.h"

#ifdef _WIN32
#include <windows.h>
#endif

#define BUFFER_SIZE 65536
#define DEFAULT_PORT 8080
#define LOG_PATH "C:\\Users\\AliceWolf13\\OS_labs\\client_launch.log"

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

// Вспомогательная функция для логирования
void write_log(const char* msg) {
    FILE* log = fopen(LOG_PATH, "a");
    if (log) {
        fprintf(log, "%s\n", msg);
        fclose(log);
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Usage: %s <myprot_url>\n", argv[0]);
        printf("Example: %s myprot://127.0.0.1:8080/data/test.txt\n", argv[0]);
        return 1;
    }

    // Лог запуска
    char logbuf[1024];
    snprintf(logbuf, sizeof(logbuf), "=== Client launched ===");
    write_log(logbuf);
    snprintf(logbuf, sizeof(logbuf), "Arguments: %d", argc);
    write_log(logbuf);
    for (int i = 0; i < argc; i++) {
        snprintf(logbuf, sizeof(logbuf), "  argv[%d]: %s", i, argv[i]);
        write_log(logbuf);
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

    // Определяем путь сохранения: рядом с client.exe
    char save_path[768] = {0};
#ifdef _WIN32
    char exe_dir[512] = {0};
    GetModuleFileNameA(NULL, exe_dir, sizeof(exe_dir));
    char* ls = strrchr(exe_dir, '\\');
    if (ls) *(ls + 1) = '\0';
    else strcpy(exe_dir, ".\\");
    snprintf(save_path, sizeof(save_path), "%s%s", exe_dir, filename);
#else
    snprintf(save_path, sizeof(save_path), "./%s", filename);
#endif

    snprintf(logbuf, sizeof(logbuf), "Save path: %s", save_path);
    write_log(logbuf);

    // Создаём сокет
    os_socket_t* sock = os_socket_create();
    if (!sock) {
        fprintf(stderr, "[CLIENT] Error creating socket\n");
        write_log("ERROR: Cannot create socket");
        return 1;
    }

    // Подключаемся
    if (os_socket_connect(sock, host, port) != 0) {
        fprintf(stderr, "[CLIENT] Connection failed\n");
        write_log("ERROR: Connection failed");
        os_socket_close(sock);
        return 1;
    }
    snprintf(logbuf, sizeof(logbuf), "Connected to %s:%d", host, port);
    write_log(logbuf);

    // Отправляем запрос
    os_socket_send(sock, argv[1], strlen(argv[1]));
    snprintf(logbuf, sizeof(logbuf), "Request sent: %s", argv[1]);
    write_log(logbuf);

    // Читаем заголовок (8 байт - размер файла)
    uint64_t file_size = 0;
    int received = 0;
    while (received < 8) {
        int n = os_socket_recv(sock, ((char*)&file_size) + received, 8 - received);
        if (n <= 0) {
            fprintf(stderr, "[CLIENT] Connection closed while reading header\n");
            write_log("ERROR: Connection closed while reading header");
            os_socket_close(sock);
            return 1;
        }
        received += n;
    }

    if (file_size == 0xFFFFFFFFFFFFFFFF) {
        fprintf(stderr, "[CLIENT] File not found on server\n");
        write_log("ERROR: File not found on server");
        os_socket_close(sock);
        return 1;
    }

    printf("[CLIENT] File size: %lld bytes\n", (long long)file_size);
    snprintf(logbuf, sizeof(logbuf), "File size received: %lld bytes", (long long)file_size);
    write_log(logbuf);

    // Открываем файл для записи
    FILE* f = fopen(save_path, "wb");
    if (!f) {
        fprintf(stderr, "[CLIENT] Error creating file: %s (errno=%d)\n", save_path, errno);
        snprintf(logbuf, sizeof(logbuf), "ERROR fopen: %s (errno=%d)", save_path, errno);
        write_log(logbuf);
        os_socket_close(sock);
        return 1;
    }
    snprintf(logbuf, sizeof(logbuf), "File opened OK: %s", save_path);
    write_log(logbuf);

    // Читаем и пишем файл кусками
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

    printf("[CLIENT] Download complete! Saved to: %s\n", save_path);
    snprintf(logbuf, sizeof(logbuf), "Download complete: %s", save_path);
    write_log(logbuf);
    write_log("");

    // Пауза, чтобы окно не закрывалось мгновенно
    printf("[CLIENT] Press Enter to exit...\n");
    getchar();

    return 0;
}