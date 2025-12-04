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