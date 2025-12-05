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
    
    printf("Optimization Level: %d\n", opt_level);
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

    const char *runtime_version_spec = argv[1];
    printf("runtime version spec: %s\n", runtime_version_spec);
    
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