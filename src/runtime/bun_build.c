// src/runtime/bun_build.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

#include "build.h"
#include "fibnvm.h"
#include "process.h"
#include "system.h" // For check_free_disk_space

#define TEMP_SRC_BASE_DIR "/tmp/fibnvm_bun_src"
// Minimal space for a large build (same 8 GB as Node for safety)
#define MIN_REQUIRED_BUILD_SPACE (8ULL * 1024 * 1024 * 1024) 

// --- Helper Functions (Reused/Modified) ---

/**
 * @brief Constructs the appropriate compiler optimization flags for Bun (passed via CMAKE_C_FLAGS).
 */
static void get_compiler_flags_bun(OptimizationLevel opt_level, char *cflags, size_t cflags_size) {
    const char *flags = "";
    // Note: Bun uses Zig/LLVM, so standard flags often apply via CMake.
    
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
            // LTO on Zig/LLVM is complex. We stick to the flags, let CMake handle the actual toolchain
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
 * @brief Performs the actual Bun compilation, make, and install steps using CMake.
 */
static int _perform_build_core_bun(const char *version, OptimizationLevel opt_level, GlobalConfig *config, const char *src_dir) {
    int status = FAILURE;
    char cflags[1024];
    
    // 1. Get Compiler Flags
    get_compiler_flags_bun(opt_level, cflags, sizeof(cflags));

    printf("\n[BUN BUILD] Attempting configuration with CFLAGS: %s\n", cflags);
    
    // Define Paths
    char build_dir[256];
    char install_target_path[256];
    snprintf(build_dir, sizeof(build_dir), "%s/build", src_dir);
    snprintf(install_target_path, sizeof(install_target_path), 
             INSTALL_DIR "/bun/v%s-%d", version, opt_level);

    // 2. Setup Build Directory (Standard CMake practice)
    if (mkdir(build_dir, 0755) == -1 && errno != EEXIST) {
        print_error_and_exit("[BUN BUILD] Failed to create build directory %s: %s", build_dir, strerror(errno));
        goto cleanup;
    }
    if (mkdir(install_target_path, 0755) == -1 && errno != EEXIST) {
        print_error_and_exit("[BUN BUILD] Failed to create installation directory %s: %s", install_target_path, strerror(errno));
        goto cleanup;
    }
    if (chdir(build_dir) != 0) {
        print_error_and_exit("[BUN BUILD] Failed to change directory to %s: %s", build_dir, strerror(errno));
        goto cleanup;
    }

    // 3. CONFIGURE (CMake)
    // Run cmake from the 'build' directory, pointing to '..' (source dir)
    char *cmake_argv[] = {
        "cmake",
        "..", // Source directory
        "-DCMAKE_INSTALL_PREFIX", install_target_path, // Installation destination
        "-DCMAKE_BUILD_TYPE=Release", // Always build Bun as Release
        // Pass CFLAGS directly
        "-DCMAKE_C_FLAGS", cflags, 
        "-DCMAKE_CXX_FLAGS", cflags,
        NULL 
    };
    
    if (execute_external_command("cmake", cmake_argv) != SUCCESS) {
        print_error_and_exit("[BUN BUILD] CMake configuration failed! Bun build requires CMake and Zig toolchains.");
        goto cleanup;
    }
    printf("[BUN BUILD] Configuration successful.\n");

    // 4. BUILD (Make)
    printf("\n[BUN BUILD] Starting Compilation (Building Runtime)...\n");
    
    char j_flag[10];
    snprintf(j_flag, sizeof(j_flag), "-j%d", config->cpu_cores + 1);

    char *make_argv[] = {
        "make",
        j_flag, 
        NULL
    };

    if (execute_external_command("make", make_argv) != SUCCESS) {
        print_error_and_exit("[BUN BUILD] Bun compilation failed! Check the output above for details.");
        goto cleanup;
    }
    printf("[BUN BUILD] Compilation successful.\n");

    // 5. INSTALL (Make Install)
    printf("\n[BUN BUILD] Installing Bun Runtime ---\n");
    
    char *install_argv[] = {
        "make", "install", NULL
    };
    
    if (execute_external_command("make", install_argv) != SUCCESS) {
        print_error_and_exit("[BUN BUILD] Bun installation failed! May require elevated permissions (sudo).");
        goto cleanup;
    }
    printf("[BUN BUILD] Installation successful at: %s\n", install_target_path);

    status = SUCCESS;

cleanup:
    // Return to a safe directory (e.g., /) before the caller cleans up the source dir
    chdir("/"); 
    return status;
}


/**
 * @brief Handles the entire Bun compilation process with self-healing fallback. (Wrapper)
 */
int build_bun_runtime(const char *version, OptimizationLevel requested_opt_level, GlobalConfig *config) {
    int status = FAILURE;

    // 0. Disk Space Check
    printf("[CHECK] Checking required disk space...\n");
    if (check_free_disk_space("/tmp", MIN_REQUIRED_BUILD_SPACE) != SUCCESS) {
        return FAILURE;
    }
    printf("[CHECK] Disk space OK (Minimum 8 GB available on /tmp).\n");
    
    // 1. Clone Source Code
    char temp_src_dir[256];
    snprintf(temp_src_dir, sizeof(temp_src_dir), "%s_%ld", TEMP_SRC_BASE_DIR, (long)getpid());

    char *git_argv[] = {
        "git", "clone", "https://github.com/oven-sh/bun", "--depth", "1",
        "-b", version, // NOTE: Bun uses tags like "bun-v1.0.0" not just "v1.0.0"
        temp_src_dir, 
        NULL 
    };
    
    printf("\n[CLONE] Starting source clone for Bun %s...\n", version);
    if (execute_external_command("git", git_argv) != SUCCESS) {
        print_error_and_exit("Failed to clone Bun source code for version %s. Check version format (e.g., bun-v1.0.0).", version);
        goto final_cleanup;
    }
    printf("[CLONE] Source code downloaded to %s.\n", temp_src_dir);

    // 2. ATTEMPT 1: Requested Optimization Level
    printf("\n[FIBNVM] ATTENTION: Starting build attempt 1 with optimization level: %d\n", requested_opt_level);
    
    if (_perform_build_core_bun(version, requested_opt_level, config, temp_src_dir) == SUCCESS) {
        printf("\n✅ Bun build successful with requested optimization level %d!\n", requested_opt_level);
        // Successful cleanup
        goto final_cleanup;
    }

    // --- FALLBACK LOGIC ---
    printf("\n[FIBNVM] ⚠️ Optimization build failed! Starting Self-Healing Fallback to OPT_LEVEL_O0...\n");

    // 3. ATTEMPT 2: Fallback to OPT_LEVEL_O0
    if (_perform_build_core_bun(version, OPT_LEVEL_O0, config, temp_src_dir) == SUCCESS) {
        printf("\n✅ Self-Healing successful! Bun built with fallback optimization OPT_LEVEL_O0.\n");
        // Successful cleanup
        goto final_cleanup;
    }

    // 4. FINAL FAILURE
    print_error_and_exit("\n❌ Both requested build and fallback build (O0) failed. FIBNVM cannot install Bun %s.", version);
    
final_cleanup:
    // 5. CLEANUP
    char rm_cmd[256];
    snprintf(rm_cmd, sizeof(rm_cmd), "rm -rf %s", temp_src_dir);
    system(rm_cmd);
    
    // Return status based on the final outcome
    return (status == SUCCESS || status == 1) ? SUCCESS : FAILURE;
}