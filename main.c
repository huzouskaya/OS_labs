#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "platform.h"

typedef struct {
    time_t timestamp;
    double temperature;
} measurement_t;

#define RAW_BUFFER_SIZE 86400
#define HOURLY_BUFFER_SIZE 720
#define DAILY_BUFFER_SIZE 365

static os_port_t* g_port = NULL;

static measurement_t raw_buffer[RAW_BUFFER_SIZE];
static int raw_count = 0;
static int raw_index = 0;

static measurement_t hourly_buffer[HOURLY_BUFFER_SIZE];
static int hourly_count = 0;
static int hourly_index = 0;

static measurement_t daily_buffer[DAILY_BUFFER_SIZE];
static int daily_count = 0;
static int daily_index = 0;

static time_t last_raw_write = 0;
static time_t last_hourly_write = 0;
static time_t last_daily_write = 0;

static volatile int g_running = 1;
static int fast_mode = 0;

void on_shutdown(void* arg) {
    (void)arg;
    g_running = 0;
}

void add_to_buffer(measurement_t* buffer, int* count, int* index, int max_size, measurement_t m) {
    buffer[*index] = m;
    *index = (*index + 1) % max_size;
    if (*count < max_size) {
        (*count)++;
    }
}

int parse_temperature(const char* line, double* temp) {
    if (strncmp(line, "TEMP:", 5) != 0) return -1;
    *temp = atof(line + 5);
    return 0;
}

static int lines_read = 0;

void read_new_data(void) {
    if (!g_port) return;
    
    char line[256];
    int read_count = 0;
    
    while (read_count < 100) {
        int n = os_port_read_line(g_port, line, sizeof(line));
        if (n <= 0) break;
        
        double temp;
        if (parse_temperature(line, &temp) == 0) {
            measurement_t m;
            m.timestamp = time(NULL);
            m.temperature = temp;
            add_to_buffer(raw_buffer, &raw_count, &raw_index, RAW_BUFFER_SIZE, m);
        }
        read_count++;
    }
    
    lines_read = read_count;
}

void write_raw_log() {
    FILE* f = fopen("raw.log", "w");
    if (!f) return;
    
    time_t now = time(NULL);
    time_t cutoff = now - 24 * 3600;
    
    fprintf(f, "# Raw temperature data (last 24 hours)\n");
    fprintf(f, "# Format: YYYY-MM-DD HH:MM:SS, Temperature\n");
    
    for (int i = 0; i < raw_count; i++) {
        int idx = (raw_index - raw_count + i + RAW_BUFFER_SIZE) % RAW_BUFFER_SIZE;
        if (raw_buffer[idx].timestamp >= cutoff) {
            char time_buf[32];
            struct tm* tm_info = localtime(&raw_buffer[idx].timestamp);
            strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
            fprintf(f, "%s, %.2f\n", time_buf, raw_buffer[idx].temperature);
        }
    }
    
    fclose(f);
}

double calculate_hourly_average() {
    time_t now = time(NULL);
    time_t hour_ago = now - 3600;
    
    double sum = 0.0;
    int count = 0;
    
    for (int i = 0; i < raw_count; i++) {
        int idx = (raw_index - raw_count + i + RAW_BUFFER_SIZE) % RAW_BUFFER_SIZE;
        if (raw_buffer[idx].timestamp >= hour_ago) {
            sum += raw_buffer[idx].temperature;
            count++;
        }
    }
    
    return (count > 0) ? sum / count : 0.0;
}

void write_hourly_log() {
    double avg = calculate_hourly_average();
    if (avg == 0.0) return;
    
    measurement_t m;
    m.timestamp = time(NULL);
    m.temperature = avg;
    add_to_buffer(hourly_buffer, &hourly_count, &hourly_index, HOURLY_BUFFER_SIZE, m);
    
    FILE* f = fopen("hourly.log", "w");
    if (!f) return;
    
    time_t now = time(NULL);
    time_t cutoff = now - 30 * 24 * 3600;
    
    fprintf(f, "# Hourly average temperature (last month)\n");
    fprintf(f, "# Format: YYYY-MM-DD HH:MM:SS, Average Temperature\n");
    
    for (int i = 0; i < hourly_count; i++) {
        int idx = (hourly_index - hourly_count + i + HOURLY_BUFFER_SIZE) % HOURLY_BUFFER_SIZE;
        if (hourly_buffer[idx].timestamp >= cutoff) {
            char time_buf[32];
            struct tm* tm_info = localtime(&hourly_buffer[idx].timestamp);
            strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
            fprintf(f, "%s, %.2f\n", time_buf, hourly_buffer[idx].temperature);
        }
    }
    
    fclose(f);
}

double calculate_daily_average() {
    time_t now = time(NULL);
    time_t day_ago = now - 86400;
    
    double sum = 0.0;
    int count = 0;
    
    for (int i = 0; i < raw_count; i++) {
        int idx = (raw_index - raw_count + i + RAW_BUFFER_SIZE) % RAW_BUFFER_SIZE;
        if (raw_buffer[idx].timestamp >= day_ago) {
            sum += raw_buffer[idx].temperature;
            count++;
        }
    }
    
    return (count > 0) ? sum / count : 0.0;
}

void write_daily_log() {
    double avg = calculate_daily_average();
    if (avg == 0.0) return;
    
    measurement_t m;
    m.timestamp = time(NULL);
    m.temperature = avg;
    add_to_buffer(daily_buffer, &daily_count, &daily_index, DAILY_BUFFER_SIZE, m);
    
    FILE* f = fopen("daily.log", "w");
    if (!f) return;
    
    time_t now = time(NULL);
    struct tm* tm_info = localtime(&now);
    int current_year = tm_info->tm_year + 1900;
    time_t year_start = 0;
    
    struct tm year_tm;
    year_tm.tm_year = current_year - 1900;
    year_tm.tm_mon = 0;
    year_tm.tm_mday = 1;
    year_tm.tm_hour = 0;
    year_tm.tm_min = 0;
    year_tm.tm_sec = 0;
    year_tm.tm_isdst = -1;
    year_start = mktime(&year_tm);
    
    fprintf(f, "# Daily average temperature (current year %d)\n", current_year);
    fprintf(f, "# Format: YYYY-MM-DD HH:MM:SS, Average Temperature\n");
    
    for (int i = 0; i < daily_count; i++) {
        int idx = (daily_index - daily_count + i + DAILY_BUFFER_SIZE) % DAILY_BUFFER_SIZE;
        if (daily_buffer[idx].timestamp >= year_start) {
            char time_buf[32];
            struct tm* tm_info = localtime(&daily_buffer[idx].timestamp);
            strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
            fprintf(f, "%s, %.2f\n", time_buf, daily_buffer[idx].temperature);
        }
    }
    
    fclose(f);
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Usage: %s <data_file> [--fast-mode]\n", argv[0]);
        printf("Example: %s data.txt\n", argv[0]);
        printf("         %s data.txt --fast-mode (1 hour = 1 minute, 1 day = 1 hour)\n", argv[0]);
        return 1;
    }

    const char* data_file = argv[1];
    
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--fast-mode") == 0) {
            fast_mode = 1;
            printf("[MAIN] Fast mode enabled (1 hour = 1 minute, 1 day = 1 hour)\n");
        }
    }

    os_set_shutdown_handler(on_shutdown, NULL);

    printf("[MAIN] Starting temperature logger\n");
    printf("[MAIN] Reading from: %s\n", data_file);
    g_port = os_port_open(data_file, 9600, 0);
    if (!g_port) {
        fprintf(stderr, "[MAIN] Error opening port! Is simulator running&\n");
        return 1;
    }
    printf("[MAIN] Port opened successfully\n");
    printf("[MAIN] Press Ctrl+C to stop\n");

    time_t now = time(NULL);
    last_raw_write = now;
    last_hourly_write = now;
    last_daily_write = now;

    while (g_running) {
        read_new_data();

        now = time(NULL);

        int raw_interval = 30;
        int hourly_interval = fast_mode ? 60 : 3600;
        int daily_interval = fast_mode ? 360 : 86400;

        if (now - last_raw_write >= raw_interval) {
            write_raw_log();
            last_raw_write = now;
        }

        if (now - last_hourly_write >= hourly_interval) {
            write_hourly_log();
            last_hourly_write = now;
            printf("[MAIN] Hourly average logged\n");
        }

        if (now - last_daily_write >= daily_interval) {
            write_daily_log();
            last_daily_write = now;
            printf("[MAIN] Daily average logged\n");
        }

        os_sleep_ms(1000);
    }

    printf("\n[MAIN] Graceful shutdown\n");
    
    write_raw_log();
    write_hourly_log();
    write_daily_log();

    if (g_port) {
        os_port_close(g_port);
        g_port = NULL;
    }

    printf("[MAIN] All logs saved\n");
    return 0;
}