#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#define DEBUG_CLI_TRIGGER_KEY 'd'
#define DEBUG_CLI_BOOT_WAIT_MS 5000
#define DEBUG_CLI_TRACE_TRIGGER_GPIO 38

bool debug_cli_triggered(uint32_t timeout_ms);
esp_err_t debug_cli_enter(void);
