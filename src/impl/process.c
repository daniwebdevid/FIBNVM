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