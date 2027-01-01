#include "sdkconfig.h"

#if defined(CONFIG_ECG_DEBUG_CLI_ENABLED) && CONFIG_ECG_DEBUG_CLI_ENABLED

#include "debug_cli.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#include "esp_console.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_rom_sys.h"

#define DEBUG_CLI_UART UART_NUM_0
#define DEBUG_CLI_I2C_SPEED_HZ 100000
#define DEBUG_CLI_I2C_SDA GPIO_NUM_8
#define DEBUG_CLI_I2C_SCL GPIO_NUM_9
#define DEBUG_CLI_OLED_ADDRESS 0x3C
#define DEBUG_CLI_RTC_ADDRESS 0x68
#define DEBUG_CLI_EEPROM_ADDRESS 0x57
#define DS3231_SECONDS_REGISTER 0x00
#define DS3231_STATUS_REGISTER 0x0F
#define DS3231_OSCILLATOR_STOP_FLAG 0x80

/* Conversion config used by the ADS1115 trace/test commands:
 * AIN0 vs GND, PGA = +/-4.096 V (bits 11:9 = 001), single-shot,
 * 860 SPS, COMP_QUE = 00 (RDY on ALERT/RDY). */
#define DEBUG_CLI_ADS1115_TEST_CONFIG 0xC3E0
/* LSB in volts for the PGA selected above: 4.096 / 32768 = 125 uV. */
#define DEBUG_CLI_ADS1115_TEST_LSB_V  (4.096 / 32768.0)

/* The two ADS1115s on the ECG front end. Chip A is 0x48 (ADDR -> GND) with
 * ALERT/RDY on GPIO21; chip B is 0x49 (ADDR -> VDD) with ALERT/RDY on GPIO7. */
#define DEBUG_CLI_ADS1115_ADDRESS_A    0x48
#define DEBUG_CLI_ADS1115_ADDRESS_B    0x49
#define DEBUG_CLI_ADS1115_ALERT_GPIO_A GPIO_NUM_21
#define DEBUG_CLI_ADS1115_ALERT_GPIO_B GPIO_NUM_7
/* SCL wait timeout for the ADS1115 devices. Matches the value the main app
 * uses for the same chips; the ESP32-S3 default is 2000 us and 100 us is far
 * too tight, causing transient SCL disturbances to be reported as NACK. */
#define DEBUG_CLI_ADS1115_SCL_WAIT_US 5000

static const char *TAG = "DebugCLI";
static bool s_uart_ready;
static volatile uint32_t s_ads1115_isr_count;
static bool s_temporary_i2c_bus_owned;
static bool s_gpio_isr_service_installed;

extern i2c_master_bus_handle_t bus_handle;
extern SemaphoreHandle_t xMutex;
extern i2c_master_dev_handle_t rtc_handle;

static esp_err_t ads1115_write_register(i2c_master_dev_handle_t dev,
                                        uint8_t reg,
                                        uint16_t value);
static esp_err_t ads1115_read_register(i2c_master_dev_handle_t dev,
                                       uint8_t reg,
                                       uint16_t *value);
static int command_ads1115_test(int argc, char **argv);
static int command_ads1115_test_b(int argc, char **argv);

static void IRAM_ATTR ads1115_alert_isr(void *arg)
{
    s_ads1115_isr_count++;
    SemaphoreHandle_t ready = (SemaphoreHandle_t)arg;
    BaseType_t higher_priority_task_woken = pdFALSE;
    xSemaphoreGiveFromISR(ready, &higher_priority_task_woken);
    if (higher_priority_task_woken) {
        portYIELD_FROM_ISR();
    }
}

static esp_err_t ensure_uart(void)
{
    if (s_uart_ready) {
        return ESP_OK;
    }

    if (!uart_is_driver_installed(DEBUG_CLI_UART)) {
        esp_err_t err = uart_driver_install(DEBUG_CLI_UART, 1024, 0, 0, NULL, 0);
        if (err != ESP_OK) {
            return err;
        }
    }
    uart_vfs_dev_use_driver(DEBUG_CLI_UART);
    s_uart_ready = true;
    return ESP_OK;
}

bool debug_cli_triggered(uint32_t timeout_ms)
{
    if (ensure_uart() != ESP_OK) {
        ESP_LOGE(TAG, "Could not initialize the debug UART");
        return false;
    }

    uart_flush_input(DEBUG_CLI_UART);
    printf("\nPress '%c' within %lu ms for the hardware DebugCLI...\n",
           DEBUG_CLI_TRIGGER_KEY, (unsigned long)timeout_ms);
    fflush(stdout);

    uint8_t rx_byte = 0;
    TickType_t start = xTaskGetTickCount();
    TickType_t wait_ticks = pdMS_TO_TICKS(timeout_ms);

    while ((xTaskGetTickCount() - start) < wait_ticks) {
        int len = uart_read_bytes(DEBUG_CLI_UART, &rx_byte, 1,
                                  pdMS_TO_TICKS(50));
        if (len > 0 &&
            (rx_byte == DEBUG_CLI_TRIGGER_KEY ||
             rx_byte == (DEBUG_CLI_TRIGGER_KEY - 32))) {
            uart_flush_input(DEBUG_CLI_UART);
            ESP_LOGI(TAG, "Boot trigger '%c' detected", DEBUG_CLI_TRIGGER_KEY);
            return true;
        }
    }
    return false;
}

static esp_err_t with_temporary_i2c_bus(i2c_master_bus_handle_t *bus)
{
    s_temporary_i2c_bus_owned = false;
    if (bus_handle != NULL) {
        *bus = bus_handle;
        return ESP_OK;
    }

    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = DEBUG_CLI_I2C_SDA,
        .scl_io_num = DEBUG_CLI_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .intr_priority = 0,
        .trans_queue_depth = 0,
        .flags = {
            .enable_internal_pullup = false,
        },
    };

    esp_err_t err = i2c_new_master_bus(&bus_config, bus);
    s_temporary_i2c_bus_owned = (err == ESP_OK);
    return err;
}

static esp_err_t release_temporary_i2c_bus(i2c_master_bus_handle_t bus)
{
    esp_err_t err = ESP_OK;
    if (bus != NULL && s_temporary_i2c_bus_owned) {
        err = i2c_del_master_bus(bus);
    }
    s_temporary_i2c_bus_owned = false;
    return err;
}

static esp_err_t probe_i2c_address(i2c_master_bus_handle_t bus, uint16_t address)
{
    return i2c_master_probe(bus, address, 100);
}

static esp_err_t read_rtc_register(i2c_master_dev_handle_t dev,
                                   uint8_t reg, uint8_t *value)
{
    esp_err_t err = ESP_ERR_INVALID_RESPONSE;
    for (unsigned attempt = 1; attempt <= 3; attempt++) {
        err = i2c_master_transmit_receive(
            dev, &reg, 1, value, 1, pdMS_TO_TICKS(100));
        if (err == ESP_OK) {
            return ESP_OK;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return err;
}

static int command_i2c_scan(int argc, char **argv)
{
    if (argc != 1) {
        printf("Usage: i2c scan\n");
        return 1;
    }

    i2c_master_bus_handle_t bus = NULL;
    esp_err_t err = with_temporary_i2c_bus(&bus);
    if (err != ESP_OK) {
        printf("I2C bus setup failed: %s\n", esp_err_to_name(err));
        return 1;
    }

    printf("     0  1  2  3  4  5  6  7  8  9  a  b  c  d  e  f\n");
    unsigned device_count = 0;
    for (unsigned row = 0; row < 128; row += 16) {
        printf("%02x: ", row);
        for (unsigned col = 0; col < 16; col++) {
            unsigned address = row + col;
            if (address == 0) {
                printf("-- ");
                continue;
            }

            err = probe_i2c_address(bus, address);
            if (err == ESP_OK) {
                printf("%02x ", address);
                device_count++;
            } else {
                printf("-- ");
            }
        }
        printf("\n");
    }

    printf("Found %u I2C device(s) at 100 kHz.\n", device_count);
    release_temporary_i2c_bus(bus);
    return 0;
}

static int command_i2c_probe(int argc, char **argv)
{
    if (argc != 2) {
        printf("Usage: i2c probe <7-bit-hex-address>\n");
        printf("Example: i2c probe 3c\n");
        return 1;
    }

    char *end = NULL;
    unsigned long address = strtoul(argv[1], &end, 16);
    if (*end != '\0' || address == 0 || address > 0x7F) {
        printf("Invalid 7-bit I2C address: %s\n", argv[1]);
        return 1;
    }

    i2c_master_bus_handle_t bus = NULL;
    esp_err_t err = with_temporary_i2c_bus(&bus);
    if (err == ESP_OK) {
        err = probe_i2c_address(bus, (uint16_t)address);
    }

    if (err == ESP_OK) {
        printf("PASS: device acknowledged at 0x%02lX\n", address);
    } else {
        if (address == 0x68 && rtc_handle != NULL) {
            const uint8_t seconds_reg = DS3231_SECONDS_REGISTER;
            uint8_t seconds;
            esp_err_t read_err = read_rtc_register(
                rtc_handle, seconds_reg, &seconds);
            if (read_err == ESP_OK) {
                printf("PASS: DS3231 register read at 0x68 succeeded (seconds=0x%02X)\n",
                       seconds);
                err = ESP_OK;
                release_temporary_i2c_bus(bus);
                return 0;
            }
            printf("DS3231 direct register read: %s\n", esp_err_to_name(read_err));
        }
        printf("FAIL: no response at 0x%02lX: %s\n",
               address, esp_err_to_name(err));
    }

    if (bus != NULL) {
        release_temporary_i2c_bus(bus);
    }
    return err == ESP_OK ? 0 : 1;
}

static int command_i2c_dispatch(int argc, char **argv)
{
    if (argc < 2) {
        printf("Usage: i2c scan | i2c probe <hex-address>\n");
        return 1;
    }
    if (strcmp(argv[1], "scan") == 0) {
        return command_i2c_scan(1, argv);
    }
    if (strcmp(argv[1], "probe") == 0) {
        if (argc != 3) {
            printf("Usage: i2c probe <7-bit-hex-address>\n");
            return 1;
        }
        char *probe_args[] = { argv[0], argv[2] };
        return command_i2c_probe(2, probe_args);
    }
    printf("Unknown I2C subcommand: %s\n", argv[1]);
    return 1;
}

static int command_oled_probe(int argc, char **argv)
{
    if (argc != 1) {
        printf("Usage: oled probe\n");
        return 1;
    }

    i2c_master_bus_handle_t bus = NULL;
    esp_err_t err = with_temporary_i2c_bus(&bus);
    if (err == ESP_OK) {
        err = i2c_master_probe(bus, DEBUG_CLI_OLED_ADDRESS, 100);
    }

    if (err == ESP_OK) {
        printf("PASS: SSD1306 OLED acknowledged at 0x%02X\n",
               DEBUG_CLI_OLED_ADDRESS);
    } else {
        printf("FAIL: SSD1306 OLED did not acknowledge at 0x%02X: %s\n",
               DEBUG_CLI_OLED_ADDRESS, esp_err_to_name(err));
    }

    if (bus != NULL) {
        release_temporary_i2c_bus(bus);
    }
    return err == ESP_OK ? 0 : 1;
}

static int command_oled_dispatch(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "probe") == 0) {
        return command_oled_probe(1, argv);
    }
    printf("Usage: oled probe\n");
    return 1;
}

static int command_eeprom_dispatch(int argc, char **argv)
{
    if (argc != 2 || strcmp(argv[1], "test") != 0) {
        printf("Usage: eeprom test\n");
        return 1;
    }

    i2c_master_bus_handle_t bus = NULL;
    i2c_master_dev_handle_t dev = NULL;
    esp_err_t err = with_temporary_i2c_bus(&bus);
    if (err != ESP_OK) {
        printf("FAIL: I2C bus setup: %s\n", esp_err_to_name(err));
        return 1;
    }

    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = DEBUG_CLI_EEPROM_ADDRESS,
        .scl_speed_hz = DEBUG_CLI_I2C_SPEED_HZ,
        .scl_wait_us = 100,
    };
    err = i2c_master_bus_add_device(bus, &dev_config, &dev);
    if (err != ESP_OK) {
        printf("FAIL: AT24C32 device setup: %s\n", esp_err_to_name(err));
        release_temporary_i2c_bus(bus);
        return 1;
    }

    err = i2c_master_probe(bus, DEBUG_CLI_EEPROM_ADDRESS, 100);
    if (err != ESP_OK) {
        printf("FAIL: AT24C32 at 0x%02X did not acknowledge: %s\n",
               DEBUG_CLI_EEPROM_ADDRESS, esp_err_to_name(err));
        i2c_master_bus_rm_device(dev);
        release_temporary_i2c_bus(bus);
        return 1;
    }

    const uint8_t address_bytes[2] = {0x00, 0x00};
    uint8_t first_byte = 0;
    err = i2c_master_transmit_receive(dev, address_bytes, sizeof(address_bytes),
                                      &first_byte, 1, pdMS_TO_TICKS(100));
    if (err == ESP_OK) {
        printf("PASS: AT24C32 at 0x%02X read address 0x0000: 0x%02X\n",
               DEBUG_CLI_EEPROM_ADDRESS, first_byte);
    } else {
        printf("FAIL: AT24C32 read address 0x0000: %s\n",
               esp_err_to_name(err));
    }

    i2c_master_bus_rm_device(dev);
    release_temporary_i2c_bus(bus);
    return err == ESP_OK ? 0 : 1;
}

static int command_rtc_dispatch(int argc, char **argv)
{
    if (argc != 2 || strcmp(argv[1], "test") != 0) {
        printf("Usage: rtc test\n");
        return 1;
    }

    i2c_master_bus_handle_t bus = NULL;
    i2c_master_dev_handle_t dev = rtc_handle;
    esp_err_t err = with_temporary_i2c_bus(&bus);
    if (err != ESP_OK) {
        printf("FAIL: I2C bus setup: %s\n", esp_err_to_name(err));
        return 1;
    }
    if (dev == NULL) {
        printf("FAIL: DS3231 device handle is unavailable\n");
        err = ESP_ERR_NOT_FOUND;
        goto cleanup;
    }

    uint8_t seconds[2];
    const uint8_t seconds_reg = DS3231_SECONDS_REGISTER;
    for (unsigned i = 0; i < 2; i++) {
        if (i != 0) {
            vTaskDelay(pdMS_TO_TICKS(1500));
        }
        err = read_rtc_register(dev, seconds_reg, &seconds[i]);
        if (err != ESP_OK) {
            printf("FAIL: DS3231 seconds read %u: %s\n", i + 1, esp_err_to_name(err));
            goto cleanup;
        }
        if ((seconds[i] & 0x80) || (seconds[i] >> 4) > 5 || (seconds[i] & 0x0F) > 9) {
            printf("FAIL: invalid DS3231 seconds register: 0x%02X\n", seconds[i]);
            err = ESP_FAIL;
            goto cleanup;
        }
        printf("DS3231 seconds read %u: %02u\n", i + 1,
               (unsigned)((seconds[i] >> 4) * 10 + (seconds[i] & 0x0F)));
    }

    const uint8_t status_reg = DS3231_STATUS_REGISTER;
    uint8_t status;
    err = read_rtc_register(dev, status_reg, &status);
    if (err != ESP_OK) {
        printf("FAIL: DS3231 status read: %s\n", esp_err_to_name(err));
        goto cleanup;
    }
    if (seconds[0] == seconds[1]) {
        printf("FAIL: DS3231 seconds did not advance\n");
        err = ESP_FAIL;
        goto cleanup;
    }
    if (status & DS3231_OSCILLATOR_STOP_FLAG) {
        printf("WARNING: oscillator-stop flag is set; date/time may be unreliable.\n");
        printf("The flag is not cleared by this test.\n");
    }

cleanup:
    esp_err_t cleanup_err = release_temporary_i2c_bus(bus);
    if (cleanup_err != ESP_OK) {
        printf("FAIL: I2C bus cleanup: %s\n", esp_err_to_name(cleanup_err));
        err = cleanup_err;
    }
    if (err == ESP_OK) {
        printf("PASS: DS3231 responded and its seconds advanced; "
               "date/time accuracy was not checked.\n");
    }
    return err == ESP_OK ? 0 : 1;
}

static void trace_trigger_pulse(void)
{
    gpio_set_level(DEBUG_CLI_TRACE_TRIGGER_GPIO, 1);
    esp_rom_delay_us(20);
    gpio_set_level(DEBUG_CLI_TRACE_TRIGGER_GPIO, 0);
}

static int command_ads1115_dispatch(int argc, char **argv)
{
    if (argc < 2) {
        printf("Usage: ads1115 test [count] | ads1115 test2 [count] | ads1115 trace [count]\n");
        return 1;
    }
    if (strcmp(argv[1], "test") == 0) {
        return command_ads1115_test(argc, argv);
    }
    if (strcmp(argv[1], "test2") == 0) {
        return command_ads1115_test_b(argc, argv);
    }
    if (strcmp(argv[1], "trace") == 0) {
        unsigned count = 10;
        if (argc == 3) {
            char *end = NULL;
            unsigned long parsed = strtoul(argv[2], &end, 10);
            if (*end != '\0' || parsed < 1 || parsed > 100) {
                printf("Invalid count: %s (1-100)\n", argv[2]);
                return 1;
            }
            count = (unsigned)parsed;
        } else if (argc != 2) {
            printf("Usage: ads1115 trace [count]\n");
            return 1;
        }

        gpio_config_t trigger_config = {
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = (1ULL << DEBUG_CLI_TRACE_TRIGGER_GPIO),
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        esp_err_t err = gpio_config(&trigger_config);
        if (err != ESP_OK) {
            printf("FAIL: could not configure trace trigger GPIO%d: %s\n",
                   DEBUG_CLI_TRACE_TRIGGER_GPIO, esp_err_to_name(err));
            return 1;
        }
        gpio_set_level(DEBUG_CLI_TRACE_TRIGGER_GPIO, 0);

        i2c_master_bus_handle_t bus = NULL;
        err = with_temporary_i2c_bus(&bus);
        if (err != ESP_OK) {
            printf("FAIL: I2C bus setup: %s\n", esp_err_to_name(err));
            return 1;
        }

        i2c_device_config_t dev_config = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = 0x48,
            .scl_speed_hz = DEBUG_CLI_I2C_SPEED_HZ,
            .scl_wait_us = DEBUG_CLI_ADS1115_SCL_WAIT_US,
        };
        i2c_master_dev_handle_t dev = NULL;
        err = i2c_master_bus_add_device(bus, &dev_config, &dev);
        if (err != ESP_OK) {
            printf("FAIL: ADS1115 device setup: %s\n", esp_err_to_name(err));
            release_temporary_i2c_bus(bus);
            return 1;
        }

        err = i2c_master_probe(bus, 0x48, 100);
        if (err != ESP_OK) {
            printf("FAIL: ADS1115 0x48 did not acknowledge: %s\n",
                   esp_err_to_name(err));
            i2c_master_bus_rm_device(dev);
            release_temporary_i2c_bus(bus);
            return 1;
        }

        printf("ADS1115 trace: trigger GPIO%d, AIN0/GND, 100 kHz I2C\n",
               DEBUG_CLI_TRACE_TRIGGER_GPIO);
        printf("Run one Rigol capture per invocation. scope trigger: GPIO%d rising edge\n",
               DEBUG_CLI_TRACE_TRIGGER_GPIO);

        unsigned read_count = 0;
        for (unsigned i = 0; i < count; i++) {
            trace_trigger_pulse();

            err = ads1115_write_register(dev, 2, 0x0000);
            if (err == ESP_OK) {
                err = ads1115_write_register(dev, 3, 0x8000);
            }
            if (err == ESP_OK) {
                err = ads1115_write_register(dev, 1, DEBUG_CLI_ADS1115_TEST_CONFIG);
            }
            esp_rom_delay_us(1300);

            uint16_t raw = 0;
            esp_err_t read_err =
                (err == ESP_OK) ? ads1115_read_register(dev, 0, &raw) : err;
            if (read_err == ESP_OK) {
                read_count++;
                int16_t signed_raw = (int16_t)raw;
                printf("[TRACE %02u] raw=0x%04X signed=%6d\n",
                       i + 1, raw, signed_raw);
            } else {
                printf("[TRACE %02u] I2C/ADC FAIL: %s\n",
                       i + 1, esp_err_to_name(read_err));
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        i2c_master_bus_rm_device(dev);
        release_temporary_i2c_bus(bus);
        gpio_reset_pin(DEBUG_CLI_TRACE_TRIGGER_GPIO);

        printf("ADS1115 trace complete: %u/%u reads succeeded\n",
               read_count, count);
        return read_count == count ? 0 : 1;
    }
    printf("Unknown ADS1115 subcommand: %s\n", argv[1]);
    return 1;
}

static esp_err_t ads1115_write_register(i2c_master_dev_handle_t dev,
                                        uint8_t reg,
                                        uint16_t value)
{
    uint8_t data[3] = {
        reg,
        (uint8_t)(value >> 8),
        (uint8_t)(value & 0xff),
    };
    return i2c_master_transmit(dev, data, sizeof(data), pdMS_TO_TICKS(100));
}

static esp_err_t ads1115_read_register(i2c_master_dev_handle_t dev,
                                       uint8_t reg,
                                       uint16_t *value)
{
    uint8_t data[2];
    esp_err_t err = i2c_master_transmit_receive(dev, &reg, 1, data,
                                                sizeof(data),
                                                pdMS_TO_TICKS(100));
    if (err == ESP_OK) {
        *value = ((uint16_t)data[0] << 8) | data[1];
    }
    return err;
}

static int ads1115_test_chip(int argc, char **argv,
                             uint8_t address, int alert_gpio,
                             const char *label, const char *usage)
{
    unsigned count = 10;
    if (argc > 3) {
        printf("Usage: %s\n", usage);
        return 1;
    }
    if (argc == 3) {
        char *end = NULL;
        unsigned long parsed = strtoul(argv[2], &end, 10);
        if (*end != '\0' || parsed < 1 || parsed > 100) {
            printf("Invalid count: %s (1-100)\n", argv[2]);
            return 1;
        }
        count = (unsigned)parsed;
    }

    i2c_master_bus_handle_t bus = NULL;
    esp_err_t err = with_temporary_i2c_bus(&bus);
    if (err != ESP_OK) {
        printf("FAIL: I2C bus setup: %s\n", esp_err_to_name(err));
        return 1;
    }

    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = address,
        .scl_speed_hz = DEBUG_CLI_I2C_SPEED_HZ,
        .scl_wait_us = DEBUG_CLI_ADS1115_SCL_WAIT_US,
    };
    i2c_master_dev_handle_t dev = NULL;
    err = i2c_master_bus_add_device(bus, &dev_config, &dev);
    if (err != ESP_OK) {
        printf("FAIL: ADS1115 device setup: %s\n", esp_err_to_name(err));
        release_temporary_i2c_bus(bus);
        return 1;
    }

    err = i2c_master_probe(bus, address, 100);
    if (err != ESP_OK) {
        printf("FAIL: ADS1115 %s did not acknowledge: %s\n",
               label, esp_err_to_name(err));
        i2c_master_bus_rm_device(dev);
        release_temporary_i2c_bus(bus);
        return 1;
    }

    err = ads1115_write_register(dev, 2, 0x0000);
    if (err == ESP_OK) {
        err = ads1115_write_register(dev, 3, 0x8000);
    }
    if (err != ESP_OK) {
        /* Rare transient NACK right after probe: retry once so the test
         * reflects the hardware rather than a bus glitch, but report it. */
        vTaskDelay(pdMS_TO_TICKS(2));
        err = ads1115_write_register(dev, 2, 0x0000);
        if (err == ESP_OK) {
            err = ads1115_write_register(dev, 3, 0x8000);
        }
        if (err == ESP_OK) {
            printf("NOTE: RDY threshold write needed one retry (transient NACK)\n");
        }
    }
    if (err != ESP_OK) {
        printf("FAIL: could not set RDY threshold registers: %s\n",
               esp_err_to_name(err));
        i2c_master_bus_rm_device(dev);
        release_temporary_i2c_bus(bus);
        return 1;
    }

    uint16_t lo_thresh = 0;
    uint16_t hi_thresh = 0;
    uint16_t config = 0;
    err = ads1115_read_register(dev, 2, &lo_thresh);
    if (err == ESP_OK) {
        err = ads1115_read_register(dev, 3, &hi_thresh);
    }
    if (err == ESP_OK) {
        err = ads1115_read_register(dev, 1, &config);
    }
    if (err != ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(2));
        err = ads1115_read_register(dev, 2, &lo_thresh);
        if (err == ESP_OK) {
            err = ads1115_read_register(dev, 3, &hi_thresh);
        }
        if (err == ESP_OK) {
            err = ads1115_read_register(dev, 1, &config);
        }
    }
    if (err != ESP_OK) {
        printf("WARN: register readback failed: %s (LO=0x%04X HI=0x%04X CONFIG=0x%04X)\n",
               esp_err_to_name(err), lo_thresh, hi_thresh, config);
    }
    printf("ADS1115 %s register check: LO=0x%04X HI=0x%04X CONFIG=0x%04X\n",
           label, lo_thresh, hi_thresh, config);

    gpio_config_t alert_config = {
        .intr_type = GPIO_INTR_NEGEDGE,
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << alert_gpio),
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    err = gpio_config(&alert_config);
    if (err != ESP_OK) {
        printf("FAIL: GPIO%d configuration: %s\n", alert_gpio, esp_err_to_name(err));
        i2c_master_bus_rm_device(dev);
        release_temporary_i2c_bus(bus);
        return 1;
    }

    SemaphoreHandle_t ready = xSemaphoreCreateBinary();
    if (ready == NULL) {
        printf("FAIL: could not create ALERT/RDY semaphore\n");
        i2c_master_bus_rm_device(dev);
        release_temporary_i2c_bus(bus);
        return 1;
    }

    /* The GPIO ISR service is installed once and left in place; installing it
     * again on repeated invocations logs a confusing "already installed"
     * error, so only install it the first time. */
    if (!s_gpio_isr_service_installed) {
        err = gpio_install_isr_service(0);
        if (err == ESP_OK) {
            s_gpio_isr_service_installed = true;
        } else if (err != ESP_ERR_INVALID_STATE) {
            printf("FAIL: could not install GPIO ISR service: %s\n",
                   esp_err_to_name(err));
            vSemaphoreDelete(ready);
            i2c_master_bus_rm_device(dev);
            release_temporary_i2c_bus(bus);
            return 1;
        } else {
            s_gpio_isr_service_installed = true;
        }
    }
    err = gpio_isr_handler_add(alert_gpio, ads1115_alert_isr, ready);
    if (err != ESP_OK) {
        printf("FAIL: could not attach GPIO%d ISR: %s\n",
               alert_gpio, esp_err_to_name(err));
        vSemaphoreDelete(ready);
        i2c_master_bus_rm_device(dev);
        release_temporary_i2c_bus(bus);
        return 1;
    }

    s_ads1115_isr_count = 0;
    unsigned interrupt_count = 0;
    unsigned read_count = 0;
    unsigned start_retry_count = 0;

    printf("Running %u ADS1115 (%s) single-shot conversions...\n", count, label);
    for (unsigned i = 0; i < count; i++) {
        bool start_retried = false;
        err = ads1115_write_register(dev, 1, DEBUG_CLI_ADS1115_TEST_CONFIG);
        if (err != ESP_OK) {
            /* A single NACK right after setup is usually a transient bus
             * glitch. Retry once so the result reflects the hardware, but
             * keep it visible so a real fault is never masked. */
            vTaskDelay(pdMS_TO_TICKS(2));
            err = ads1115_write_register(dev, 1, DEBUG_CLI_ADS1115_TEST_CONFIG);
            if (err == ESP_OK) {
                start_retry_count++;
                start_retried = true;
            }
        }
        if (err != ESP_OK) {
            printf("[%02u] FAIL: could not start conversion: %s\n",
                   i + 1, esp_err_to_name(err));
            continue;
        }

        bool interrupt_received = false;
        if (xSemaphoreTake(ready, pdMS_TO_TICKS(100)) == pdTRUE) {
            interrupt_count++;
            interrupt_received = true;
        }

        uint16_t raw = 0;
        esp_err_t read_err = ads1115_read_register(dev, 0, &raw);
        if (read_err == ESP_OK) {
            read_count++;
            int16_t signed_raw = (int16_t)raw;
            printf("[%02u] %sIRQ=%s raw=0x%04X signed=%6d",
                   i + 1,
                   start_retried ? "start=RETRY " : "",
                   interrupt_received ? "YES" : "NO",
                   raw,
                   signed_raw);
            printf(" approx=%.6f V\n",
                   (double)signed_raw * DEBUG_CLI_ADS1115_TEST_LSB_V);
        } else {
            printf("[%02u] %sIRQ=%s conversion read FAIL: %s\n",
                   i + 1,
                   start_retried ? "start=RETRY " : "",
                   interrupt_received ? "YES" : "NO",
                   esp_err_to_name(read_err));
        }
    }

    printf("ADS1115 %s test result: interrupts=%u/%u reads=%u/%u retries=%u ISR_count=%lu\n",
           label, interrupt_count, count, read_count, count, start_retry_count,
           (unsigned long)s_ads1115_isr_count);

    gpio_isr_handler_remove(alert_gpio);
    vSemaphoreDelete(ready);
    i2c_master_bus_rm_device(dev);
    release_temporary_i2c_bus(bus);

    if (interrupt_count == count && read_count == count) {
        printf("PASS: ADS1115 %s ALERT/RDY and conversion reads are working.\n", label);
        return 0;
    }
    if (read_count == count) {
        printf("PARTIAL: ADS1115 %s conversions read correctly, but ALERT/RDY interrupts failed.\n", label);
        return 1;
    }
    printf("FAIL: ADS1115 %s conversion reads and/or ALERT/RDY interrupt verification failed.\n", label);
    return 1;
}

static int command_ads1115_test(int argc, char **argv)
{
    if (argc < 2 || strcmp(argv[1], "test") != 0) {
        printf("Usage: ads1115 test [count]\n");
        return 1;
    }
    return ads1115_test_chip(argc, argv,
                             DEBUG_CLI_ADS1115_ADDRESS_A,
                             DEBUG_CLI_ADS1115_ALERT_GPIO_A,
                             "0x48", "ads1115 test [count]");
}

static int command_ads1115_test_b(int argc, char **argv)
{
    if (argc < 2 || strcmp(argv[1], "test2") != 0) {
        printf("Usage: ads1115 test2 [count]\n");
        return 1;
    }
    return ads1115_test_chip(argc, argv,
                             DEBUG_CLI_ADS1115_ADDRESS_B,
                             DEBUG_CLI_ADS1115_ALERT_GPIO_B,
                             "0x49", "ads1115 test2 [count]");
}

static int command_reboot(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    printf("Rebooting...\n");
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_restart();
    return 0;
}

esp_err_t debug_cli_enter(void)
{
    esp_err_t err = ensure_uart();
    if (err != ESP_OK) {
        return err;
    }

    /*
     * The boot console may already own UART0. esp_console_new_repl_uart()
     * installs the UART driver itself, so release that existing driver before
     * the REPL helper is allowed to install it again.
     */
    if (uart_is_driver_installed(DEBUG_CLI_UART)) {
        uart_driver_delete(DEBUG_CLI_UART);
    }

    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t repl_config =
        ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    repl_config.prompt = "ecg-debug>";
    repl_config.max_cmdline_length = 256;

    esp_console_dev_uart_config_t uart_config =
        ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    err = esp_console_new_repl_uart(&uart_config, &repl_config, &repl);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not create console REPL: %s",
                 esp_err_to_name(err));
        return err;
    }

    ESP_ERROR_CHECK(esp_console_register_help_command());

    const esp_console_cmd_t i2c_cmd = {
        .command = "i2c",
        .help = "I2C commands: i2c scan | i2c probe <hex-address>",
        .func = &command_i2c_dispatch,
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&i2c_cmd));

    const esp_console_cmd_t oled_probe_cmd = {
        .command = "oled",
        .help = "OLED commands: oled probe",
        .func = &command_oled_dispatch,
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&oled_probe_cmd));

    const esp_console_cmd_t rtc_cmd = {
        .command = "rtc",
        .help = "DS3231 commands: rtc test",
        .func = &command_rtc_dispatch,
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&rtc_cmd));

    const esp_console_cmd_t eeprom_cmd = {
        .command = "eeprom",
        .help = "AT24C32 commands: eeprom test",
        .func = &command_eeprom_dispatch,
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&eeprom_cmd));

    const esp_console_cmd_t ads1115_test_cmd = {
        .command = "ads1115",
        .help = "ADS1115 commands: ads1115 test [count] | ads1115 test2 [count] | ads1115 trace [count]",
        .func = &command_ads1115_dispatch,
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&ads1115_test_cmd));

    const esp_console_cmd_t reboot_cmd = {
        .command = "reboot",
        .help = "Restart the ESP32-S3",
        .func = &command_reboot,
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&reboot_cmd));

    printf("\nESP32-ECGMonitor Hardware DebugCLI\n");
    printf("Commands: help, i2c scan, i2c probe <hex>, oled probe, "
           "rtc test, eeprom test, ads1115 test/test2/trace, reboot\n");
    fflush(stdout);

    ESP_LOGI(TAG, "Starting esp_console REPL");
    err = esp_console_start_repl(repl);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not start console REPL: %s",
                 esp_err_to_name(err));
    }
    return err;
}

#endif
