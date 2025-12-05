src:
    core:
        main.c
```C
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
```
        cli.c
```C
// src/core/cli.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h> // Required for getopt_long
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <dirent.h>

// Kita hanya perlu meng-include header file kita sendiri
#include "cli.h"
#include "fibnvm.h"
#include "system.h" // Berisi print_error_and_exit, parse_runtime_spec, list_installed_runtimes
#include "process.h" // Berisi manage_symlink, remove_active_symlink
// #include "build.h" // Uncomment this when you implement the full build logic

// --- Option Parsing Setup (The Professional Part) ---

/**
 * @brief Defines the available long options, including optimization flags.
 */
static struct option long_options[] = {
    // Optimization Flags. The 'flag' is 0, so the index (0, 1, 2...)
    // will be returned in long_index and used to map to OptimizationLevel.
    {"o0", no_argument, 0, 0},     // 0 -> OPT_LEVEL_O0 (Default)
    {"lpo", no_argument, 0, 0},    // 1 -> OPT_LEVEL_LPO
    {"midpo", no_argument, 0, 0},  // 2 -> OPT_LEVEL_MIDPO
    {"hpo", no_argument, 0, 0},    // 3 -> OPT_LEVEL_HPO
    {"epo", no_argument, 0, 0},    // 4 -> OPT_LEVEL_EPO

    // Utility Flags
    {"help", no_argument, 0, 'h'},
    {"version", no_argument, 0, 'v'},
    {0, 0, 0, 0} // Sentinel: Must be the last element
};

/**
 * @brief Maps the index from getopt_long (0-4) to the OptimizationLevel enum.
 */
static OptimizationLevel get_opt_level_from_index(int opt_index) {
    if (opt_index >= 0 && opt_index <= OPT_LEVEL_EPO) {
        return (OptimizationLevel)opt_index;
    }
    return OPT_LEVEL_O0; 
}

// --- Main CLI Dispatcher ---

int parse_and_dispatch_command(int argc, char *argv[], GlobalConfig *config) {
    if (argc < 2) {
        print_help();
        return SUCCESS;
    }

    const char *command = argv[1];
    optind = 1; // Reset getopt's index to 1 to include the command for flag searching
    
    OptimizationLevel opt_level = OPT_LEVEL_O0; 

    // 1. First Pass: Parse all flags to find the optimization level and global flags
    int opt;
    int long_index = 0;
    
    while ((opt = getopt_long(argc, argv, "hv", long_options, &long_index)) != -1) {
        if (opt == 0) {
            opt_level = get_opt_level_from_index(long_index);
            
        } else if (opt == 'h') {
            print_help();
            return SUCCESS;
            
        } else if (opt == 'v') {
            print_version();
            return SUCCESS;
            
        } else if (opt == '?') {
            return FAILURE;
        }
    }
    
    // 2. Command Dispatch
    
    if (strcmp(command, "install") == 0) {
        return handle_install(argc - 2, argv + 2, config, opt_level);
        
    } else if (strcmp(command, "use") == 0) {
        return handle_use(argc - 2, argv + 2, config);

    } else if (strcmp(command, "list") == 0 || strcmp(command, "ls") == 0) {
        return handle_list(config);

    } else if (strcmp(command, "uninstall") == 0 || strcmp(command, "rm") == 0) {
        // argc - 2: total args minus 'fibnvm' and 'uninstall'
        // argv + 2: pointer to the first argument after 'uninstall'
        return handle_uninstall(argc - 2, argv + 2, config);
        
    } else if (strcmp(command, "help") == 0) {
        print_help();
        return SUCCESS;
        
    } else if (strcmp(command, "version") == 0) {
        print_version();
        return SUCCESS;
        
    } else {
        print_error_and_exit("Unknown command '%s'. Use 'fibnvm help' for usage information.", command);
        return FAILURE;
    }
}


// --- Helper Functions Definitions ---

void print_help() {
    printf("FIBNVM - Fast Integrated Build Node Version Manager\n\n");
    printf("Usage: fibnvm <command> [arguments] [options]\n\n");
    printf("Commands:\n");
    printf("  install <runtime>@<version> [options]  Install a runtime version (e.g., node@21.0.0).\n");
    printf("  use <runtime>@<version>               Switch to an installed runtime version.\n");
    printf("  list, ls                              List all installed runtime versions.\n");
    printf("  uninstall, rm <runtime>@<version>     Uninstall all instances of a specific version.\n");
    printf("  help, -h                              Show this help message.\n");
    printf("  version, -v                           Show the FIBNVM version.\n");
    printf("\nOptimization Options (Use only one with 'install'):\n");
    printf("  --o0      No optimization (Default).\n");
    printf("  --lpo     Low Performance Output (-O2).\n");
    printf("  --midpo   Medium Performance Output (-O3, -fomit-frame-pointer).\n");
    printf("  --hpo     High Performance Output (-O3, --march=native).\n");
    printf("  --epo     Extreme Performance Output (-O3, --march=native, -flto).\n");
    printf("\n");
}

void print_version() {
    printf("FIBNVM Version 1.0.0-MVP\n");
}

/**
 * @brief Converts the OptimizationLevel enum to a readable string (e.g., "HPO (High Performance)").
 */
const char *get_opt_level_string(OptimizationLevel opt_level) {
    switch (opt_level) {
        case OPT_LEVEL_O0: return "O0 (No Optimization)";
        case OPT_LEVEL_LPO: return "LPO (Low Performance)";
        case OPT_LEVEL_MIDPO: return "MIDPO (Medium Performance)";
        case OPT_LEVEL_HPO: return "HPO (High Performance)";
        case OPT_LEVEL_EPO: return "EPO (Extreme Performance)";
        default: return "Unknown";
    }
}

// --- Command Handler Definitions ---

/**
 * @brief Handles the 'list' command logic.
 * Calls the system utility to scan and print runtimes.
 */
int handle_list(GlobalConfig *config) {
    // This is the correct logic which calls the utility function
    return list_installed_runtimes(config);
}


/**
 * @brief Handles the 'install' command logic.
 */
int handle_install(int argc, char *argv[], GlobalConfig *config, OptimizationLevel opt_level) {
    (void)config; // Suppress unused parameter warning
    if (argc < 1) {
        print_error_and_exit("The 'install' command requires a runtime and version (e.g., node@21.0.0).");
    }

    const char *runtime_version_spec = argv[0];
    
    char runtime_name[10];
    char version[20];
    
    if (parse_runtime_spec(runtime_version_spec, runtime_name, version) != SUCCESS) {
        return FAILURE; 
    }
    
    // We already have the correct get_opt_level_string helper defined below
    const char *opt_level_str = get_opt_level_string(opt_level);

    printf("--- INSTALLER DISPATCHED ---\n");
    printf("Runtime: **%s**\n", runtime_name);
    printf("Version: **%s**\n", version);
    printf("Optimization Flag: **%s**\n", opt_level_str);
    printf("----------------------------\n");
    
    // Placeholder for actual build/clone logic
    // The previous implementation for cloning is now here:
    /*
    char *git_argv[] = {
        "git",
        "clone",
        "https://github.com/nodejs/node",
        "--depth", "1",
        "-b", version, // Use the parsed version
        "/tmp/node_src", // Temporary directory
        NULL 
    };
    
    printf("Starting source clone...\n");
    
    int clone_status = execute_external_command("/usr/bin/git", git_argv); 
    
    if (clone_status != SUCCESS) {
        print_error_and_exit("Failed to clone %s source code. Git exit code: %d", runtime_name, clone_status);
        return FAILURE;
    }
    // ... continue with build/install
    */
    
    return SUCCESS;
}


/**
 * @brief Handles the 'use' command logic (Advanced: finds best optimized version).
 */
int handle_use(int argc, char *argv[], GlobalConfig *config) {
    if (argc < 1) {
        print_error_and_exit("The 'use' command requires a runtime and version (e.g., node@21.0.0).");
    }

    const char *runtime_version_spec = argv[0];
    
    char runtime_name[10];
    char version[20];
    InstalledRuntime best_match; 

    if (parse_runtime_spec(runtime_version_spec, runtime_name, version) != SUCCESS) {
        return FAILURE; 
    }
    
    // --- PENCARIAN INSTALASI TERBAIK ---
    printf("--- FIBNVM USE DISPATCHED ---\n");
    printf("Runtime: **%s**, Target Version: **%s**\n", runtime_name, version);
    
    if (find_best_runtime_instance(runtime_name, version, &best_match) != SUCCESS) {
        print_error_and_exit("No installed version of %s %s found. Please run 'fibnvm install %s@%s' first.", 
                             runtime_name, version, runtime_name, version);
        return FAILURE;
    }
    
    const char *opt_display = get_opt_level_string(best_match.opt_level);
    printf("-> Found Best Match: Version %s [%s]\n", best_match.version, opt_display);
    printf("-> Installation Path: %s\n", best_match.install_path);
    printf("------------------------------\n");

    // 3. Manage Symlinks
    if (manage_symlink(runtime_name, best_match.install_path) != SUCCESS) {
        return FAILURE; 
    }
    
    // 4. Update GlobalConfig Struct (perlu memastikan ini tidak terbuang karena 'config' tidak terpakai)
    if (strcmp(runtime_name, "node") == 0) {
        strncpy(config->active_node_version, best_match.version, sizeof(config->active_node_version) - 1);
        config->active_node_version[sizeof(config->active_node_version) - 1] = '\0';
    } else if (strcmp(runtime_name, "bun") == 0) {
        strncpy(config->active_bun_version, best_match.version, sizeof(config->active_bun_version) - 1);
        config->active_bun_version[sizeof(config->active_bun_version) - 1] = '\0';
    }

    printf("✅ Successfully set %s %s [%s] as the active runtime.\n", 
           runtime_name, best_match.version, opt_display);
    printf("------------------------------\n");

    // Perbaiki warning 'unused parameter config' dengan menyimpan config setelah update
    // save_config(config); // (Jika sudah diimplementasikan)

    return SUCCESS;
}


/**
 * @brief Handles the 'uninstall' command logic.
 */
int handle_uninstall(int argc, char *argv[], GlobalConfig *config) {
    if (argc < 1) {
        print_error_and_exit("The 'uninstall' command requires a runtime and version (e.g., node@21.0.0).");
    }

    const char *runtime_version_spec = argv[0];
    char runtime_name[10];
    char version[20];
    int match_count = 0;
    
    // 1. Parse Specification
    if (parse_runtime_spec(runtime_version_spec, runtime_name, version) != SUCCESS) {
        return FAILURE; 
    }

    printf("--- FIBNVM UNINSTALL DISPATCHED ---\n");
    printf("Runtime: **%s**, Target Version: **%s**\n", runtime_name, version);
    printf("-----------------------------------\n");

    // 2. Check if the version is currently active
    int is_active = 0;
    if (strcmp(runtime_name, "node") == 0 && strcmp(version, config->active_node_version) == 0) {
        is_active = 1;
    } else if (strcmp(runtime_name, "bun") == 0 && strcmp(version, config->active_bun_version) == 0) {
        is_active = 1;
    }
    
    // 3. Scan and Delete all matching instances
    DIR *runtime_dir;
    struct dirent *version_entry;
    char runtime_path[256];

    snprintf(runtime_path, sizeof(runtime_path), "%s/%s", INSTALL_DIR, runtime_name);

    if ((runtime_dir = opendir(runtime_path)) == NULL) {
        printf("Runtime %s is not installed. Nothing to uninstall.\n", runtime_name);
        return SUCCESS; 
    }
    
    while ((version_entry = readdir(runtime_dir)) != NULL) {
        if (strcmp(version_entry->d_name, ".") == 0 || strcmp(version_entry->d_name, "..") == 0 || version_entry->d_name[0] != 'v') {
            continue;
        }

        char installed_version[20];
        char *hyphen_pos = strchr(version_entry->d_name, '-');
        size_t version_len;

        if (hyphen_pos != NULL) {
            version_len = hyphen_pos - (version_entry->d_name + 1); 
        } else {
            version_len = strlen(version_entry->d_name + 1); 
        }

        strncpy(installed_version, version_entry->d_name + 1, version_len);
        installed_version[version_len] = '\0';
        
        if (strcmp(installed_version, version) == 0) {
            char install_path[512];
            snprintf(install_path, sizeof(install_path), "%s/%s", runtime_path, version_entry->d_name);
            
            printf("  -> Uninstalling instance: %s\n", install_path);

            // Perlu fungsi recursive_delete dari system_utils
            if (recursive_delete(install_path) == SUCCESS) {
                printf("  ✅ Successfully removed: %s\n", version_entry->d_name);
                match_count++;
            } else {
                fprintf(stderr, "  ❌ Warning: Failed to fully remove %s. Check permissions.\n", install_path);
            }
        }
    }
    closedir(runtime_dir);

    if (match_count == 0) {
        printf("No installed version of %s %s found to uninstall.\n", runtime_name, version);
        return SUCCESS; 
    }

    // 4. Cleanup Active Status if necessary
    if (is_active) {
        printf("\n[CLEANUP] Uninstalled version was active. Removing active symlinks...\n");

        if (remove_active_symlink(runtime_name) == SUCCESS) { // Memanggil fungsi dari process.h
            if (strcmp(runtime_name, "node") == 0) {
                strcpy(config->active_node_version, "none");
            } else if (strcmp(runtime_name, "bun") == 0) {
                strcpy(config->active_bun_version, "none");
            }
        } else {
             fprintf(stderr, "  ❌ Warning: Failed to remove active symlink for %s.\n", runtime_name);
        }
    }
    
    printf("\n✅ Uninstallation of %s %s complete. Total instances removed: %d.\n", runtime_name, version, match_count);
    // save_config(config); // (Jika sudah diimplementasikan)
    return SUCCESS;
}
```
    impl:
        path_mgmt.c:
```C
// src/impl/path_mgmt.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>     // For symlink, unlink
#include <errno.h>      // For errno, EEXIST
#include <sys/stat.h>   // For stat

#include "fibnvm.h"
#include "system.h" // Includes manage_symlink declaration

// The standard binary directory where symlinks should point
#define BIN_DIR "/usr/local/bin"

/**
 * @brief Manages the symlinks for the active runtime (node/npm/npx).
 * * @param runtime_name The name of the runtime ("node" or "bun").
 * @param install_path The full path to the installed runtime directory (e.g., .../v21.0.0-hpo).
 * @return int SUCCESS (0) or FAILURE (1).
 */
int manage_symlink(const char *runtime_name, const char *install_path) {
    
    // Node.js requires symlinks for: node, npm, npx
    // Bun requires: bun
    const char *bins_to_link[4];
    int count = 0;

    if (strcmp(runtime_name, "node") == 0) {
        bins_to_link[0] = "node";
        bins_to_link[1] = "npm";
        bins_to_link[2] = "npx";
        bins_to_link[3] = NULL; // Sentinel
    } else if (strcmp(runtime_name, "bun") == 0) {
        bins_to_link[0] = "bun";
        bins_to_link[1] = NULL; // Sentinel
    } else {
        print_error_and_exit("Internal error: Cannot link unsupported runtime '%s'.", runtime_name);
        return FAILURE;
    }

    // Loop through all necessary binaries
    for (int i = 0; bins_to_link[i] != NULL; i++) {
        const char *bin_name = bins_to_link[i];
        
        char target_bin_path[512]; // Source: The binary inside the installation folder
        char link_path[512];       // Destination: The path in /usr/local/bin
        
        // 1. Construct target binary path (e.g., /usr/local/fibnvm/node/v21/bin/node)
        snprintf(target_bin_path, sizeof(target_bin_path), "%s/bin/%s", install_path, bin_name);
        
        // 2. Construct link path (e.g., /usr/local/bin/node)
        snprintf(link_path, sizeof(link_path), "%s/%s", BIN_DIR, bin_name);

        // --- Symlink Management Logic ---

        // A. Check if the link already exists (unlink it first to ensure update)
        struct stat s;
        if (lstat(link_path, &s) == 0) {
            // Check if it's already a symlink managed by us (optional, but good practice)
            // For now, just unlink anything that exists in that spot
            if (unlink(link_path) != 0) {
                // This usually requires root/sudo access
                print_error_and_exit("Failed to remove existing file/symlink at %s: %s.\nDid you run FIBNVM with 'sudo'?", link_path, strerror(errno));
                return FAILURE;
            }
            printf("Removed old link: %s\n", link_path);
        }

        // B. Create the new symlink
        if (symlink(target_bin_path, link_path) != 0) {
            // Symlink failed, likely due to permission issues
            print_error_and_exit("Failed to create symlink from %s to %s: %s.\nEnsure FIBNVM has necessary permissions (sudo).", target_bin_path, link_path, strerror(errno));
            return FAILURE;
        }
        
        printf("Created new link: %s -> %s\n", link_path, target_bin_path);
    }

    return SUCCESS;
}
```
        process.c:
```C
// src/impl/process.c
// ----------------------------------------------------------------------------
// Process Utilities for FIBNVM: External command execution and symlink management.
// ----------------------------------------------------------------------------

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>     // For fork, execvp, symlink, unlink
#include <sys/wait.h>   // For waitpid
#include <errno.h>      // For errno and strerror
#include <sys/types.h>  // For file descriptor types (good practice)

#include "system.h"     // For print_error_and_exit
#include "fibnvm.h"     // For SUCCESS/FAILURE and related definitions

// Konstanta yang mendefinisikan direktori symlink aktif
// Asumsi: SYMLINK_DIR (e.g., /usr/local/bin) didefinisikan di suatu tempat (misalnya system.h)
#define SYMLINK_DIR "/usr/local/bin" 


// ----------------------------------------------------------------------------
// I. SYMLINK MANAGEMENT
// ----------------------------------------------------------------------------

/**
 * @brief Creates or updates the active symlink in the system's execution path.
 * * This function ensures that the runtime command (e.g., 'node') points to the currently 
 * 'used' installed version.
 * * @param runtime_name The name of the runtime (e.g., "node").
 * @param target_path The full path to the installed runtime directory.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int manage_symlink(const char *runtime_name, const char *target_path) {
    char symlink_path[256];
    
    // Construct the full path to the symlink target (e.g., /usr/local/bin/node)
    snprintf(symlink_path, sizeof(symlink_path), "%s/%s", SYMLINK_DIR, runtime_name); 

    // 1. Attempt to remove existing symlink first.
    // unlink() will fail if the file doesn't exist (errno=ENOENT). We ignore that specific failure.
    if (unlink(symlink_path) != 0 && errno != ENOENT) {
        print_error_and_exit(
            "Failed to remove old symlink at %s: %s (Check permissions, try running with 'sudo')", 
            symlink_path, 
            strerror(errno)
        );
        return FAILURE;
    }

    // 2. Create the new symlink.
    // target_path (destination) -> symlink_path (source in PATH)
    if (symlink(target_path, symlink_path) == 0) {
        printf("Created symlink: %s -> %s\n", symlink_path, target_path);
        return SUCCESS;
    } else {
        print_error_and_exit(
            "Failed to create symlink at %s: %s (Try running with 'sudo')", 
            symlink_path, 
            strerror(errno)
        );
        return FAILURE;
    }
}

/**
 * @brief Removes the active symlink from the system's execution path.
 * * This function MUST NOT be defined in system_utils.c.
 * * @param runtime_name The name of the runtime (e.g., "node").
 * @return int SUCCESS (0) or FAILURE (1).
 */
int remove_active_symlink(const char *runtime_name) {
    char symlink_path[256];
    snprintf(symlink_path, sizeof(symlink_path), "%s/%s", SYMLINK_DIR, runtime_name);

    if (unlink(symlink_path) == 0) {
        printf("[CLEANUP] Removed active symlink: %s\n", symlink_path);
        return SUCCESS;
    } else if (errno == ENOENT) {
        // Symlink not found, success for cleanup purposes.
        return SUCCESS;
    } else {
        // Other failures (e.g., permission)
        fprintf(stderr, "FIBNVM Warning: Failed to remove symlink %s: %s. Requires manual cleanup or root permission.\n", 
                symlink_path, 
                strerror(errno));
        return FAILURE;
    }
}


// ----------------------------------------------------------------------------
// II. EXTERNAL COMMAND EXECUTION
// ----------------------------------------------------------------------------

/**
 * @brief Executes an external command (like 'git' or 'make') and waits for its completion.
 * * This function uses fork() and execvp() for robust command execution.
 * * @param path The command to execute (e.g., "git"). execvp uses PATH lookup.
 * @param argv Arguments vector for the command (must be NULL-terminated).
 * @return int The exit status of the executed command (0 for success).
 */
int execute_external_command(const char *path, char *const argv[]) {
    pid_t pid = fork();
    
    if (pid == -1) {
        // Fork failed
        print_error_and_exit("Failed to fork process for command '%s': %s", path, strerror(errno));
        return FAILURE;
    } else if (pid == 0) {
        // Child process: Execute the external command
        
        // execvp looks up the executable in the system's PATH.
        if (execvp(path, argv) == -1) {
            // execvp only returns on failure
            fprintf(stderr, "FIBNVM FATAL ERROR: Failed to execute command '%s': %s\n", path, strerror(errno));
            exit(FAILURE); // Exit the child process immediately
        }
    } else {
        // Parent process: Wait for the child to finish
        int status;
        
        // Wait for the specific child process (pid) to change state
        if (waitpid(pid, &status, 0) == -1) {
            print_error_and_exit("Failed to wait for child process: %s", strerror(errno));
            return FAILURE;
        }

        if (WIFEXITED(status)) {
            // Child terminated normally. Return its exit code.
            return WEXITSTATUS(status); 
        } else {
            // Child terminated abnormally (e.g., killed by signal)
            fprintf(stderr, "FIBNVM Warning: Command '%s' terminated abnormally.\n", path);
            return FAILURE;
        }
    }
    
    // Should be unreachable
    return FAILURE;
}
```
        sys_utils.c:
```C
// src/impl/system_utils.c
// System Utilities for FIBNVM: Disk I/O, Config, Metadata, CPU, dan Penghapusan Rekursif
// This file is responsible for low-level system operations that are NOT process/symlink related.

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <dirent.h>       // For opendir, readdir, struct dirent
#include <sys/statvfs.h>
#include <errno.h>
#include <sys/stat.h>     // For stat, mkdir, lstat, S_ISDIR, S_ISLNK
#include <sys/types.h>    // For lstat/stat types (fixing implicit declaration warnings)
#include <time.h>         // For time() in metadata saving
#include <stdarg.h>       // For va_list, va_start, va_end

#include "system.h"
#include "fibnvm.h"

// Konstanta direktori instalasi
#define INSTALL_DIR "/usr/local/fibnvm"
#define CONFIG_DIR "/etc/fibnvm"
#define CONFIG_FILE CONFIG_DIR "/config"

// ----------------------------------------------------------------------------
// I. PARSING & HELPER
// ----------------------------------------------------------------------------

/**
 * @brief Parses a runtime specification string (e.g., "node@21.0.0") into its components.
 * @param spec The input string (e.g., "node@21.0.0").
 * @param runtime_name Buffer (size 10) to store the extracted runtime name (e.g., "node").
 * @param version Buffer (size 20) to store the extracted version string (e.g., "21.0.0").
 * @return int SUCCESS (0) or FAILURE (1).
 */
int parse_runtime_spec(const char *spec, char *runtime_name, char *version) {
    // 1. Find the delimiter '@'
    const char *delimiter_pos = strchr(spec, '@');

    if (delimiter_pos == NULL) {
        // If '@' is not found, it's an invalid specification.
        print_error_and_exit("Invalid runtime specification '%s'. Must be in the format 'runtime@version' (e.g., node@21.0.0).", spec);
        return FAILURE;
    }

    // 2. Extract the runtime_name (part before '@')
    size_t name_len = delimiter_pos - spec;
    if (name_len >= 10) { // runtime_name size limit is 10
        print_error_and_exit("Runtime name is too long.");
        return FAILURE;
    }
    strncpy(runtime_name, spec, name_len);
    runtime_name[name_len] = '\0';

    // 3. Extract the version (part after '@')
    const char *version_start = delimiter_pos + 1;
    size_t version_len = strlen(version_start);
    if (version_len >= 20) { // version size limit is 20
        print_error_and_exit("Version string is too long.");
        return FAILURE;
    }
    strcpy(version, version_start);

    // Basic validation
    if (name_len == 0 || version_len == 0) {
        print_error_and_exit("Runtime name or version cannot be empty.");
        return FAILURE;
    }

    return SUCCESS;
}

/**
 * @brief Simple utility to get the number of CPU cores.
 * @return int The number of CPU cores, or 1 if detection fails.
 */
int get_cpu_cores() {
    long num_cores = sysconf(_SC_NPROCESSORS_ONLN);
    if (num_cores > 0) {
        return (int)num_cores;
    }
    return 1; // Default to 1 if detection fails
}

// ----------------------------------------------------------------------------
// II. CONFIGURATION I/O
// ----------------------------------------------------------------------------

/**
 * @brief Ensures the configuration directory (/etc/fibnvm) exists.
 * @return int SUCCESS (0) or FAILURE (1).
 */
static int ensure_config_directory() {
    struct stat st = {0};

    if (stat(CONFIG_DIR, &st) == -1) {
        // Directory does not exist, try to create it.
        if (mkdir(CONFIG_DIR, 0755) == -1) {
            print_error_and_exit("Failed to create configuration directory %s: %s (Try running with 'sudo').", CONFIG_DIR, strerror(errno));
            return FAILURE;
        }
    }
    return SUCCESS;
}

/**
 * @brief Loads the GlobalConfig from disk, or initializes defaults if not found.
 */
int load_config(GlobalConfig *config) {
    FILE *fp;

    // Initialize defaults first
    strcpy(config->active_node_version, "none");
    strcpy(config->active_bun_version, "none");
    config->cpu_cores = get_cpu_cores();
    config->initialized = 0;

    fp = fopen(CONFIG_FILE, "rb");
    if (fp == NULL) {
        printf("[CONFIG] Configuration file not found. Initializing defaults.\n");
        return SUCCESS;
    }

    if (fread(config, sizeof(GlobalConfig), 1, fp) != 1) {
        print_error_and_exit("Failed to read configuration file %s. File may be corrupted.", CONFIG_FILE);
        fclose(fp);
        return FAILURE;
    }
    
    fclose(fp);
    config->initialized = 1;
    printf("[CONFIG] Configuration loaded successfully from %s.\n", CONFIG_FILE);

    // Always refresh CPU core count
    config->cpu_cores = get_cpu_cores();

    return SUCCESS;
}

/**
 * @brief Saves the current GlobalConfig to disk.
 */
int save_config(GlobalConfig *config) {
    if (ensure_config_directory() != SUCCESS) {
        return FAILURE;
    }

    FILE *fp;
    fp = fopen(CONFIG_FILE, "wb");
    if (fp == NULL) {
        print_error_and_exit("Failed to open configuration file %s for writing: %s.\nEnsure FIBNVM has root permission.", CONFIG_FILE, strerror(errno));
        return FAILURE;
    }

    if (fwrite(config, sizeof(GlobalConfig), 1, fp) != 1) {
        print_error_and_exit("Failed to write configuration to file %s.", CONFIG_FILE);
        fclose(fp);
        return FAILURE;
    }
    
    fclose(fp);
    return SUCCESS;
}

// ----------------------------------------------------------------------------
// III. METADATA I/O
// ----------------------------------------------------------------------------

/**
 * @brief Saves the InstalledRuntime metadata to a binary file.
 * @param metadata The struct to save.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int save_runtime_metadata(InstalledRuntime *metadata) {
    char metadata_path[512];
    
    // Construct the path: /usr/local/fibnvm/<runtime>/<version>/metadata.bin
    snprintf(metadata_path, sizeof(metadata_path), "%s/metadata.bin", metadata->install_path);

    // Set installation timestamp
    metadata->install_time = (uint64_t)time(NULL);

    FILE *fp = fopen(metadata_path, "wb");
    if (fp == NULL) {
        print_error_and_exit("Failed to open metadata file %s for writing: %s", metadata_path, strerror(errno));
        return FAILURE;
    }

    if (fwrite(metadata, sizeof(InstalledRuntime), 1, fp) != 1) {
        print_error_and_exit("Failed to write metadata to file %s.", metadata_path);
        fclose(fp);
        return FAILURE;
    }

    fclose(fp);
    return SUCCESS;
}

/**
 * @brief Loads the InstalledRuntime metadata from a binary file.
 * @param path_to_metadata The full path to the metadata.bin file.
 * @param metadata Pointer to the struct to fill.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int load_runtime_metadata(const char *path_to_metadata, InstalledRuntime *metadata) {
    FILE *fp = fopen(path_to_metadata, "rb");
    if (fp == NULL) {
        // print_error_and_exit("Failed to open metadata file %s: %s", path_to_metadata, strerror(errno));
        return FAILURE; // This is a soft failure; metadata might just not exist.
    }

    if (fread(metadata, sizeof(InstalledRuntime), 1, fp) != 1) {
        // print_error_and_exit("Failed to read metadata from file %s.", path_to_metadata);
        fclose(fp);
        return FAILURE;
    }

    fclose(fp);
    return SUCCESS;
}

// ----------------------------------------------------------------------------
// IV. RUNTIME QUERY & LISTING
// ----------------------------------------------------------------------------

/**
 * @brief Searches the installation directory for the specified runtime/version
 * and returns the instance with the highest optimization level.
 * @param runtime_name The name of the runtime (e.g., "node").
 * @param version The specific version string (e.g., "21.0.0").
 * @param best_match Pointer to an InstalledRuntime struct to fill with the result.
 * @return int SUCCESS (0) if a match is found, FAILURE (1) otherwise.
 */
int find_best_runtime_instance(const char *runtime_name, const char *version, InstalledRuntime *best_match) {
    char runtime_path[256];
    DIR *runtime_dir;
    struct dirent *version_entry;
    int found_match = FAILURE;

    // Initialize best_match to the lowest possible opt level
    best_match->opt_level = OPT_LEVEL_O0 - 1;

    // Path ke direktori runtime (e.g., /usr/local/fibnvm/node)
    snprintf(runtime_path, sizeof(runtime_path), "%s/%s", INSTALL_DIR, runtime_name);

    if ((runtime_dir = opendir(runtime_path)) == NULL) {
        return FAILURE; // Direktori runtime tidak ada
    }

    // Loop melalui semua sub-direktori instalasi (e.g., v21.0.0-3)
    while ((version_entry = readdir(runtime_dir)) != NULL) {
        // Skip '.' and '..', and only look at directories
        if (strcmp(version_entry->d_name, ".") == 0 || strcmp(version_entry->d_name, "..") == 0) {
            continue;
        }

        char full_path[512];
        struct stat st;
        snprintf(full_path, sizeof(full_path), "%s/%s", runtime_path, version_entry->d_name);
        if (stat(full_path, &st) == -1 || !S_ISDIR(st.st_mode)) {
            continue;
        }

        char metadata_path[1024];
        InstalledRuntime current_metadata;

        // Path ke metadata.bin di dalam sub-direktori
        snprintf(metadata_path, sizeof(metadata_path), "%s/%s/metadata.bin", runtime_path, version_entry->d_name);
        
        if (load_runtime_metadata(metadata_path, &current_metadata) == SUCCESS) {
            
            // 1. Cek apakah versi cocok dengan yang diminta user
            if (strcmp(current_metadata.version, version) == 0) {
                found_match = SUCCESS;
                
                // 2. Cek apakah opt_level-nya lebih tinggi dari match terbaik saat ini
                if (current_metadata.opt_level > best_match->opt_level) {
                    *best_match = current_metadata;
                }
            }
        }
    }
    closedir(runtime_dir);

    return found_match;
}

/**
 * @brief Scans the installation directory and prints a formatted list of runtimes.
 * @param config Pointer to the global configuration struct (to check active versions).
 * @return int SUCCESS (0) or FAILURE (1).
 */
int list_installed_runtimes(GlobalConfig *config) {
    DIR *install_root_dir;
    struct dirent *runtime_entry;
    int total_found = 0;

    // Buka /usr/local/fibnvm
    if ((install_root_dir = opendir(INSTALL_DIR)) == NULL) {
        printf("No runtimes installed yet in %s.\n", INSTALL_DIR);
        return SUCCESS;
    }

    printf("\n--- Installed FIBNVM Runtimes ---\n");
    printf("%-10s %-10s %-15s %s\n", "Runtime", "Version", "Optimization", "Active");
    printf("--------------------------------------------------\n");

    // Loop melalui sub-direktori (node, bun)
    while ((runtime_entry = readdir(install_root_dir)) != NULL) {
        // Hanya proses direktori yang valid
        if (strcmp(runtime_entry->d_name, ".") == 0 || strcmp(runtime_entry->d_name, "..") == 0) {
            continue;
        }

        char runtime_dir_path_check[512];
        struct stat st_runtime;
        snprintf(runtime_dir_path_check, sizeof(runtime_dir_path_check), "%s/%s", INSTALL_DIR, runtime_entry->d_name);
        if (stat(runtime_dir_path_check, &st_runtime) == -1 || !S_ISDIR(st_runtime.st_mode)) {
            continue;
        }

        char runtime_dir_path[512];
        snprintf(runtime_dir_path, sizeof(runtime_dir_path), "%s/%s", INSTALL_DIR, runtime_entry->d_name);
        
        DIR *runtime_dir;
        struct dirent *version_entry;
        
        if ((runtime_dir = opendir(runtime_dir_path)) == NULL) {
            continue;
        }

        // Loop melalui versi instalasi (v21.0.0-3, v21.0.0-0)
        while ((version_entry = readdir(runtime_dir)) != NULL) {
            if (strcmp(version_entry->d_name, ".") == 0 || strcmp(version_entry->d_name, "..") == 0) {
                continue;
            }

            char version_dir_path_check[1024];
            struct stat st_version;
            snprintf(version_dir_path_check, sizeof(version_dir_path_check), "%s/%s", runtime_dir_path, version_entry->d_name);
            if (stat(version_dir_path_check, &st_version) == -1 || !S_ISDIR(st_version.st_mode)) {
                continue;
            }

            char metadata_path[1024];
            InstalledRuntime metadata;

            snprintf(metadata_path, sizeof(metadata_path), "%s/%s/metadata.bin", runtime_dir_path, version_entry->d_name);
            
            if (load_runtime_metadata(metadata_path, &metadata) == SUCCESS) {
                total_found++;

                const char *opt_str = "Unknown";
                switch (metadata.opt_level) {
                    case OPT_LEVEL_O0: opt_str = "O0 (Default)"; break;
                    case OPT_LEVEL_LPO: opt_str = "LPO (-O2)"; break;
                    case OPT_LEVEL_MIDPO: opt_str = "MIDPO (-O3)"; break;
                    case OPT_LEVEL_HPO: opt_str = "HPO (High)"; break;
                    case OPT_LEVEL_EPO: opt_str = "EPO (Extreme)"; break;
                    default: break;
                }

                const char *active_flag = "";
                if (strcmp(metadata.runtime_name, "node") == 0 && strcmp(metadata.version, config->active_node_version) == 0) {
                    active_flag = "  *";
                } else if (strcmp(metadata.runtime_name, "bun") == 0 && strcmp(metadata.version, config->active_bun_version) == 0) {
                    active_flag = "  *";
                }

                printf("%-10s %-10s %-15s %s\n", metadata.runtime_name, metadata.version, opt_str, active_flag);
            }
        }
        closedir(runtime_dir);
    }
    closedir(install_root_dir);

    if (total_found > 0) {
        printf("--------------------------------------------------\n");
        printf("(*) = Currently active version.\n");
    } else {
        printf("(No runtimes found)\n");
    }

    return SUCCESS;
}


// ----------------------------------------------------------------------------
// V. RECURSIVE DELETE (UNINSTALL)
// ----------------------------------------------------------------------------

/**
 * @brief Recursively deletes a directory and its contents (used for uninstall).
 * Handles files, directories, and symlinks correctly.
 * @param path The path to the directory to delete.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int recursive_delete(const char *path) {
    DIR *dir;
    struct dirent *entry;
    char full_path[1024];
    struct stat st;
    int ret = SUCCESS;

    // Buka direktori
    if ((dir = opendir(path)) == NULL) {
        if (errno == ENOENT) return SUCCESS; // Sudah tidak ada, anggap sukses.
        fprintf(stderr, "FIBNVM Error: Failed to open directory %s: %s\n", path, strerror(errno));
        return FAILURE;
    }

    // Loop melalui setiap item di direktori
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Buat path lengkap untuk item
        snprintf(full_path, sizeof(full_path), "%s/%s", path, entry->d_name);

        // Gunakan lstat untuk memeriksa tipe, penting untuk membedakan symlink
        if (lstat(full_path, &st) == -1) {
            fprintf(stderr, "FIBNVM Error: Failed to stat %s: %s\n", full_path, strerror(errno));
            ret = FAILURE;
            continue;
        }

        // Jika itu direktori (dan bukan symlink ke direktori)
        if (S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode)) {
            // Panggil rekursif
            if (recursive_delete(full_path) != SUCCESS) {
                ret = FAILURE;
            }
        } else {
            // File atau symlink (termasuk symlink ke direktori), hapus dengan unlink
            if (unlink(full_path) == -1) {
                fprintf(stderr, "FIBNVM Error: Failed to unlink %s: %s\n", full_path, strerror(errno));
                ret = FAILURE;
            }
        }
    }

    closedir(dir);

    // Hapus direktori kosong itu sendiri
    if (rmdir(path) == -1) {
        fprintf(stderr, "FIBNVM Error: Failed to remove directory %s: %s\n", path, strerror(errno));
        return FAILURE;
    }

    return ret;
}


// ----------------------------------------------------------------------------
// VI. ERROR HANDLING (Non-returning function)
// ----------------------------------------------------------------------------

/**
 * @brief Prints an error message and terminates the program immediately.
 */
void print_error_and_exit(const char *format, ...) {
    va_list args;
    fprintf(stderr, "\nFIBNVM FATAL ERROR: ");

    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);

    fprintf(stderr, "\n");
    exit(FAILURE); // Gunakan exit() karena ini adalah FATAL error
}
```

    runtime:
        bun_build.c
```C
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
```
        node_build.c:
```C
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
```
include:
    build.h:
```H
// include/build.h

#ifndef BUILD_H
#define BUILD_H

#include <fibnvm.h>

/**
 * @brief Handles the entire Node.js compilation process.
 * * This includes configuring, compiling, and installing the runtime.
 * * @param version The version string (e.g., "21.0.0").
 * @param opt_level The optimization level (O0, HPO, EPO, etc.).
 * @param config Pointer to the global configuration (used for CPU core count).
 * @return int SUCCESS (0) or FAILURE (1).
 */
int build_nodejs_runtime(const char *version, OptimizationLevel opt_level, GlobalConfig *config);

/**
 * @brief Handles the entire Bun compilation process with self-healing fallback.
 * * @param version The version string.
 * @param requested_opt_level The optimization level.
 * @param config Pointer to the global configuration (used for CPU core count).
 * @return int SUCCESS (0) or FAILURE (1).
 */
int build_bun_runtime(const char *version, OptimizationLevel requested_opt_level, GlobalConfig *config);

#endif // BUILD_H
```
    cli.h:
```H
// include/cli.h

#ifndef CLI_H
#define CLI_H

// Dependencies (untuk GlobalConfig dan OptimizationLevel)
#include "fibnvm.h" 

// --- Public CLI Functions ---

/**
 * @brief Parses command line arguments and dispatches to the correct handler.
 */
int parse_and_dispatch_command(int argc, char *argv[], GlobalConfig *config);

// --- Command Handlers Prototypes ---
int handle_install(int argc, char *argv[], GlobalConfig *config, OptimizationLevel opt_level);
int handle_use(int argc, char *argv[], GlobalConfig *config);
int handle_list(GlobalConfig *config);
int handle_uninstall(int argc, char *argv[], GlobalConfig *config);

// --- Helper/Utility Prototypes ---
void print_help();
void print_version();
const char *get_opt_level_string(OptimizationLevel opt_level);

#endif // CLI_H
```
    fibnvm.h:
```H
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
```
    process.h:
```H
// include/process.h

#ifndef PROCESS_H
#define PROCESS_H

#include <fibnvm.h>

/**
 * @brief Executes an external command and streams its output live to the console.
 * * @param path The path to the executable (e.g., "/usr/bin/git").
 * @param argv An array of string arguments for the command (must be NULL-terminated).
 * @return int The exit status of the child process (0 for success, non-zero for failure).
 */
int execute_external_command(const char *path, char *const argv[]);

#endif // PROCESS_H
```
    system.h:
```H
// include/system.h

#ifndef SYSTEM_H
#define SYSTEM_H

#include <fibnvm.h>
#define CONFIG_DIR "/etc/fibnvm"
#define CONFIG_FILE CONFIG_DIR "/config"

/**
 * @brief Parses a runtime specification string (e.g., "node@21.0.0") into its components.
 * * @param spec The input string (e.g., "node@21.0.0").
 * @param runtime_name Buffer to store the extracted runtime name (e.g., "node").
 * @param version Buffer to store the extracted version string (e.g., "21.0.0").
 * @return int SUCCESS (0) or FAILURE (1).
 */
int parse_runtime_spec(const char *spec, char *runtime_name, char *version);

/**
 * @brief Manages the symlinks for the active runtime (node/npm/npx).
 * * @param runtime_name The name of the runtime ("node" or "bun").
 * @param install_path The full path to the installed runtime directory.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int manage_symlink(const char *runtime_name, const char *install_path);

/**
 * @brief Scans the installation directory and prints a formatted list of runtimes.
 * @param config Pointer to the global configuration struct (to check active versions).
 * @return int SUCCESS (0) or FAILURE (1).
 */
int list_installed_runtimes(GlobalConfig *config);

/**
 * @brief Retrieves the number of online CPU cores available on the system.
 * @return int The number of CPU cores (minimum 1), or 0 on fatal error.
 */
int get_cpu_cores();

/**
 * @brief Checks if there is enough free space on the filesystem containing the given path.
 * * @param path The path to check (e.g., /tmp for source, /usr/local/fibnvm for install).
 * @param required_bytes The minimum required free space in bytes (e.g., 5GB).
 * @return int SUCCESS (0) if enough space is available, FAILURE (1) otherwise.
 */
int check_free_disk_space(const char *path, uint64_t required_bytes);

/**
 * @brief Loads the GlobalConfig from disk (/etc/fibnvm/config).
 * @param config Pointer to the GlobalConfig struct to populate.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int load_config(GlobalConfig *config);

/**
 * @brief Saves the current GlobalConfig to disk.
 * @param config Pointer to the GlobalConfig struct to save.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int save_config(GlobalConfig *config);

/**
 * @brief Saves the metadata struct to the installation directory.
 * @param metadata Pointer to the InstalledRuntime struct to save.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int save_runtime_metadata(InstalledRuntime *metadata);

/**
 * @brief Loads the metadata struct for a single installed runtime.
 * @param path_to_metadata Full path to the metadata.bin file.
 * @param metadata Pointer to the InstalledRuntime struct to populate.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int load_runtime_metadata(const char *path_to_metadata, InstalledRuntime *metadata);

/**
 * @brief Searches the installation directory for the specified runtime/version
 * and returns the instance with the highest optimization level.
 * @param runtime_name The name of the runtime (e.g., "node").
 * @param version The specific version string (e.g., "21.0.0").
 * @param best_match Pointer to an InstalledRuntime struct to fill with the result.
 * @return int SUCCESS (0) if a match is found, FAILURE (1) otherwise.
 */
int find_best_runtime_instance(const char *runtime_name, const char *version, InstalledRuntime *best_match);

/**
 * @brief Recursively deletes a directory and its contents (used for uninstall).
 * @param path The path to the directory to delete.
 * @return int SUCCESS (0) or FAILURE (1).
 */
int recursive_delete(const char *path);

/**
 * @brief Removes the active symlink for a given runtime (e.g., /usr/local/bin/node).
 * @param runtime_name The name of the runtime (e.g., "node").
 * @return int SUCCESS (0) or FAILURE (1).
 */
int remove_active_symlink(const char *runtime_name);

/**
 * @brief Prints an error message and terminates the program immediately.
 */
void print_error_and_exit(const char *format, ...) __attribute__((noreturn)); // <-- WAJIB DITAMBAHKAN

int execute_external_command(const char *path, char *const argv[]);

#endif // SYSTEM_H
```
makefile:
# --- 1. CONFIGURATION ---

# Compiler and Flags
CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -I./include
LDFLAGS = 
LIBS = 

# Directories
SRC_DIR = src
CORE_DIR = $(SRC_DIR)/core
IMPL_DIR = $(SRC_DIR)/impl
BIN_DIR = /usr/local/bin
MAN_DIR = /usr/local/share/man/man1

# Source Files
CORE_SRCS = $(CORE_DIR)/main.c $(CORE_DIR)/cli.c
IMPL_SRCS = $(IMPL_DIR)/system_utils.c $(IMPL_DIR)/process.c

# Combine all source files
SRCS = $(CORE_SRCS) $(IMPL_SRCS)

# Object Files (will be placed in the current directory for simplicity)
OBJS = $(SRCS:.c=.o)
TARGET = fibnvm


# --- 2. BUILD TARGETS ---

# Default target: build the executable
all: $(TARGET)

$(TARGET): $(OBJS)
	@echo "LNK: $^"
	$(CC) $(LDFLAGS) $^ -o $@ $(LIBS)
	@echo "✅ Build Complete: $(TARGET)"

# Generic rule for compiling .c files into .o files
%.o: %.c
	@echo "CC: $<"
	$(CC) $(CFLAGS) -c $< -o $@


# --- 3. CLEANUP ---

.PHONY: clean
clean:
	@echo "Cleaning intermediate object files..."
	rm -f $(OBJS) $(CORE_DIR)/*.o $(IMPL_DIR)/*.o
	@echo "Cleaning target executable..."
	rm -f $(TARGET)
	@echo "Cleanup Complete."


# --- 4. INSTALLATION ---

.PHONY: install
install: all
	@echo "--- Installing FIBNVM ---"
	# 1. Install the main executable
	install -m 755 $(TARGET) $(BIN_DIR)
	@echo "Installed executable to $(BIN_DIR)/$(TARGET)"
	
	# 2. Install the man page
	install -m 644 doc/fibnvm.1 $(MAN_DIR)
	@echo "Installed man page to $(MAN_DIR)/fibnvm.1"
	
	# 3. Create necessary installation directories if they don't exist
	# (INSTALL_DIR: /usr/local/fibnvm, CONFIG_DIR: /etc/fibnvm)
	@mkdir -p /usr/local/fibnvm
	@mkdir -p /etc/fibnvm
	@echo "Created FIBNVM directories."
	@echo "✅ Installation Complete. Run 'sudo fibnvm help'."


# --- 5. UNINSTALLATION ---

.PHONY: uninstall
uninstall:
	@echo "--- Uninstalling FIBNVM ---"
	# 1. Remove the executable
	rm -f $(BIN_DIR)/$(TARGET)
	@echo "Removed executable: $(BIN_DIR)/$(TARGET)"
	
	# 2. Remove the man page
	rm -f $(MAN_DIR)/fibnvm.1
	@echo "Removed man page: $(MAN_DIR)/fibnvm.1"

	# Note: We do NOT remove /usr/local/fibnvm or /etc/fibnvm
	# as they contain user data (installed runtimes and config).
	@echo "⚠️ WARNING: Runtime data in /usr/local/fibnvm and config in /etc/fibnvm"
	@echo "⚠️ have been left intact. Delete them manually if needed."
	@echo "✅ Uninstallation Complete."