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