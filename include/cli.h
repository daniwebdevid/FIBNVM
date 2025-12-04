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