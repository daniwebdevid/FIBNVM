// include/fibnvm.h

#ifndef FIBNVM_H
#define FIBNVM_H

#include <stdint.h>
#include <sys/types.h>

// --- STATUS CODES ---
#define SUCCESS 0
#define FAILURE 1

// --- CORE DIRECTORY DEFINITIONS ---

// Base directory for all runtime installations (e.g., /usr/local/fibnvm/node/vX.X-Y)
#define INSTALL_DIR "/usr/local/fibnvm" 

// Directory where the active symlinks are created (e.g., /usr/local/bin/node)
#define SYMLINK_DIR "/usr/local/bin" // <-- NEW: Ini yang memperbaiki error SYMLINK_DIR

/**
 * @brief Defines the optimization levels available for compiling runtimes.
 */
typedef enum {
    OPT_LEVEL_O0 = 0,      // Default (No optimization)
    OPT_LEVEL_LPO,         // Low Performance Output: -O2 -pipe
    OPT_LEVEL_MIDPO,       // Medium Performance Output: -O3 -pipe -fomit-frame-pointer
    OPT_LEVEL_HPO,         // High Performance Output: -O3 -march=native
    OPT_LEVEL_EPO          // Extreme Performance Output: -O3 -march=native -flto
} OptimizationLevel;

/**
 * @brief Represents an installed runtime instance.
 */
typedef struct {
    char runtime_name[10];      // "node" or "bun"
    char version[20];           // e.g., "v21.0.0"
    char install_path[256];     // e.g., "/usr/local/fibnvm/node/v21.0.0-3"
    OptimizationLevel opt_level; // The flag used to compile this instance
    uint64_t install_time;      // Timestamp of installation
} InstalledRuntime;

/**
 * @brief Global configuration loaded from /etc/fibnvm/config.
 */
typedef struct {
    char active_node_version[20];
    char active_bun_version[20];
    int cpu_cores;                  // Detected CPU cores for -j<N> flag
    uint8_t initialized;            // Flag to check if config was loaded successfully
} GlobalConfig;

#endif // FIBNVM_H