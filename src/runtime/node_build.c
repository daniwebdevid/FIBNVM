#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <time.h>      // <-- NEW: For install_time timestamp

#include "build.h"
#include "fibnvm.h"
#include "process.h"
#include "system.h"

// Base temporary directory for source clone
#define TEMP_SRC_BASE_DIR "/tmp/fibnvm_node_src" 
// Required minimum space for large build (8 GB)
#define MIN_REQUIRED_BUILD_SPACE (8ULL * 1024 * 1024 * 1024) 

// --- STATIC HELPER FUNCTIONS ---

/**
 * @brief Constructs the appropriate optimization flags based on the enum.
 * * Implements the full logic for HPO (--march=native) and EPO (-flto).
 */
static void get_compiler_flags(OptimizationLevel opt_level, char *cflags, size_t cflags_size) {
    const char *flags = "";

    switch (opt_level) {
        case OPT_LEVEL_O0:
            flags = "-O0";
            break;
            
        case OPT_LEVEL_LPO:
            flags = "-O2 -pipe";
            break;
            
        case OPT_LEVEL_MIDPO:
            flags = "-O3 -pipe -fomit-frame-pointer";
            break;
            
        case OPT_LEVEL_HPO:
            flags = "-O3 -pipe -march=native"; 
            break;
            
        case OPT_LEVEL_EPO:
            flags = "-O3 -pipe -march=native -flto"; 
            break;
            
        default:
            flags = "-O0";
            break;
    }

    strncpy(cflags, flags, cflags_size);
    cflags[cflags_size - 1] = '\0';
}

/**
 * @brief Performs the actual Node.js configuration, make, and install steps.
 * * This is the core build logic.
 * @return int SUCCESS (0) or FAILURE (1).
 */
static int _perform_build_core(const char *version, OptimizationLevel opt_level, GlobalConfig *config, const char *src_dir) {
    int status = FAILURE;
    char cflags[1024];
    
    // 1. Get Compiler Flags
    get_compiler_flags(opt_level, cflags, sizeof(cflags));

    // 2. CONFIGURE: Prepare the build environment
    printf("\n[BUILD] Attempting configuration with flags: %s\n", cflags);
    
    char install_target_path[256];
    // Path: /usr/local/fibnvm/node/v21.0.0-3
    snprintf(install_target_path, sizeof(install_target_path), 
             INSTALL_DIR "/node/v%s-%d", version, opt_level);

    // Create the target directory 
    if (mkdir(install_target_path, 0755) == -1 && errno != EEXIST) {
        print_error_and_exit("Failed to create installation directory %s: %s", install_target_path, strerror(errno));
        goto cleanup;
    }

    // Change directory to the source folder
    if (chdir(src_dir) != 0) {
        print_error_and_exit("[BUILD] Failed to change directory to %s: %s", src_dir, strerror(errno));
        goto cleanup;
    }
    
    char *configure_argv[] = {
        "./configure",
        "--prefix", install_target_path, 
        "--without-dtrace", 
        "--without-perf-counters",
        "--with-intl=none", 
        "--optimization-flags", cflags,
        NULL
    };
    
    if (execute_external_command("./configure", configure_argv) != SUCCESS) {
        print_error_and_exit("[BUILD] Node.js configuration failed! Check the output above for errors.");
        goto cleanup;
    }
    printf("[BUILD] Configuration successful.\n");

    // 3. BUILD: Compile the source code
    printf("\n[BUILD] Starting Compilation (Building Runtime) ---\n");
    
    char j_flag[10];
    snprintf(j_flag, sizeof(j_flag), "-j%d", config->cpu_cores + 1);

    char *make_argv[] = {
        "make",
        j_flag, 
        NULL
    };

    if (execute_external_command("make", make_argv) != SUCCESS) {
        print_error_and_exit("[BUILD] Node.js compilation failed! Check the output above for details.");
        goto cleanup;
    }
    printf("[BUILD] Compilation successful.\n");

    // 4. INSTALL: Copy binaries
    printf("\n[BUILD] Installing Node.js Runtime ---\n");
    
    char *install_argv[] = {
        "make", "install", NULL
    };
    
    if (execute_external_command("make", install_argv) != SUCCESS) {
        print_error_and_exit("[BUILD] Node.js installation failed! Installation may require elevated permissions (sudo).");
        goto cleanup;
    }
    printf("[BUILD] Installation successful at: %s\n", install_target_path);

    // 5. SAVE METADATA (Fase 3, Task 2)
    InstalledRuntime metadata;
    strcpy(metadata.runtime_name, "node");
    strcpy(metadata.version, version);
    strcpy(metadata.install_path, install_target_path); 
    metadata.opt_level = opt_level;
    metadata.install_time = (uint64_t)time(NULL); 
    
    if (save_runtime_metadata(&metadata) != SUCCESS) {
        fprintf(stderr, "FIBNVM Warning: Failed to save metadata for version %s. Proceeding with SUCCESS status.\n", version);
    }
    
    status = SUCCESS;

cleanup:
    // Return to a safe directory before the wrapper performs rm -rf
    if (chdir("/") != 0) {
        fprintf(stderr, "[BUILD] Warning: Failed to return to root directory.\n");
    }
    
    return status;
}

// --- PUBLIC WRAPPER FUNCTION ---

/**
 * @brief Handles the entire Node.js compilation process with self-healing fallback.
 * * It attempts to build with the requested optimization level. If it fails, 
 * * it automatically falls back to OPT_LEVEL_O0 (No Optimization) and tries again.
 */
int build_nodejs_runtime(const char *version, OptimizationLevel requested_opt_level, GlobalConfig *config) {
    
    int status = FAILURE; // Initialize status for the final return
    char temp_src_dir[256];
    char rm_cmd[256];

    // 0. Disk Space Check (Fase 2, Task 4)
    printf("[CHECK] Checking required disk space...\n");
    if (check_free_disk_space("/tmp", MIN_REQUIRED_BUILD_SPACE) != SUCCESS) {
        return FAILURE;
    }
    printf("[CHECK] Disk space OK (Minimum 8 GB available on /tmp).\n");
    
    // 1. Clone Source Code (Fase 2, Task 2)
    // Create a temporary unique directory for the source code clone
    snprintf(temp_src_dir, sizeof(temp_src_dir), "%s_%ld", TEMP_SRC_BASE_DIR, (long)getpid());

    char *git_argv[] = {
        "git", "clone", "https://github.com/nodejs/node", "--depth", "1",
        "-b", version, 
        temp_src_dir, 
        NULL 
    };
    
    printf("\n[CLONE] Starting source clone for Node.js %s...\n", version);
    if (execute_external_command("git", git_argv) != SUCCESS) {
        print_error_and_exit("Failed to clone Node.js source code for version %s.", version);
        goto final_cleanup;
    }
    printf("[CLONE] Source code downloaded to %s.\n", temp_src_dir);

    // 2. ATTEMPT 1: Requested Optimization Level
    printf("\n[FIBNVM] ATTENTION: Starting build attempt 1 with optimization level: %d\n", requested_opt_level);
    
    status = _perform_build_core(version, requested_opt_level, config, temp_src_dir);
    if (status == SUCCESS) {
        printf("\n✅ Build successful with requested optimization level %d!\n", requested_opt_level);
        goto final_cleanup;
    }

    // --- FALLBACK LOGIC ---
    printf("\n[FIBNVM] ⚠️ Optimization build failed! Starting Self-Healing Fallback to OPT_LEVEL_O0...\n");

    // 3. ATTEMPT 2: Fallback to OPT_LEVEL_O0
    status = _perform_build_core(version, OPT_LEVEL_O0, config, temp_src_dir);
    if (status == SUCCESS) {
        printf("\n✅ Self-Healing successful! Runtime built with fallback optimization OPT_LEVEL_O0.\n");
        goto final_cleanup;
    }

    // 4. FINAL FAILURE
    print_error_and_exit("\n❌ Both requested build and fallback build (O0) failed. FIBNVM cannot install Node.js %s.", version);

final_cleanup:
    // 5. CLEANUP
    snprintf(rm_cmd, sizeof(rm_cmd), "rm -rf %s", temp_src_dir);
    system(rm_cmd);
    
    return status;
}