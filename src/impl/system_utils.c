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