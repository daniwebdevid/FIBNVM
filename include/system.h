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