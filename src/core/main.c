// src/core/main.c

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <unistd.h>
#include <string.h>

#include "cli.h"    // header CLI
#include "fibnvm.h" // Global header
#include "system.h"

// --- Error Handling Implementation (No change from last turn) ---
// ... (print_error_and_exit implementation) ...

// --- Main Entry Point ---
int main(int argc, char *argv[]) {
    
    int cores = get_cpu_cores();
    printf(argv[3]);
    GlobalConfig config = {
        .active_node_version = "none",
        .active_bun_version = "none",
        .cpu_cores = cores, 
        .initialized = 1
    };

    printf("FIBNVM Initialized. Detected %d CPU cores. Using -j%d for compilation.\n", 
           config.cpu_cores, config.cpu_cores + 1);
    // Call the CLI parser and dispatch the command
    int result = parse_and_dispatch_command(argc, argv, &config);
    return result;
}