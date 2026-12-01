#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h> 
#include "platform.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static volatile int g_running = 1;

void on_shutdown(void* arg) {
    (void)arg;
    g_running = 0;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Usage: %s <output_file> [--fast-mode]\n", argv[0]);
        printf("Example: %s data.txt\n", argv[0]);
        printf("         %s data.txt --fast-mode (100x faster)\n", argv[0]);
        return 1;
    }

    int fast_mode = 0;
    int baudrate = 9600;

    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--fast-mode") == 0) {
            fast_mode = 1;
        } else if (i == 2) {
            baudrate = atoi(argv[i]);
        }
    }

    os_set_shutdown_handler(on_shutdown, NULL);

    printf("[SIM] Opening port (file): %s\n", argv[1]);
    if (fast_mode) printf("[SIM] Fast mode enabled (100x speed)\n");
    
    os_port_t* port = os_port_open(argv[1], baudrate, 1);
    if (!port) {
        fprintf(stderr, "[SIM] Error opening file!\n");
        return 1;
    }
    
    printf("[SIM] Simulator started. Press Ctrl+C to stop.\n");

    int tick = 0;
    int sleep_ms = fast_mode ? 10 : 1000;
    
    while (g_running) {
        double temp = 20.0 + 5.0 * sin((double)tick / 10.0);
        
        char buf[64];
        snprintf(buf, sizeof(buf), "TEMP:%.2f\n", temp);

        os_port_write_line(port, buf);
        
        if (!fast_mode || (tick % 100 == 0)) { 
            printf("[SIM] Sent: %s", buf); 
        }
        
        tick++;
        os_sleep_ms(sleep_ms);
    }

    printf("\n[SIM] Graceful shutdown.\n");
    os_port_close(port);
    return 0;
}