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