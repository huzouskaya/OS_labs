#include <stdio.h>
#include <stdlib.h>
#include <math.h>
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
        printf("Usage: %s <output_file>\n", argv[0]);
        printf("Example: %s data.txt\n", argv[0]);
        return 1;
    }

    os_set_shutdown_handler(on_shutdown, NULL);

    printf("[SIM] Opening port (file): %s\n", argv[1]);
    
    os_port_t* port = os_port_open(argv[1], 1); 
    if (!port) {
        fprintf(stderr, "[SIM] Error opening file!\n");
        return 1;
    }
    
    printf("[SIM] Simulator started. Press Ctrl+C to stop.\n");

    int tick = 0;
    
    while (g_running) {
        double temp = 20.0 + 5.0 * sin((double)tick / 10.0);
        
        char buf[64];
        snprintf(buf, sizeof(buf), "TEMP:%.2f\n", temp);

        os_port_write_line(port, buf);
        
        printf("[SIM] Sent: %s", buf); 
        
        tick++;
        os_sleep_ms(1000);
    }

    printf("\n[SIM] Graceful shutdown.\n");
    os_port_close(port);
    return 0;
}