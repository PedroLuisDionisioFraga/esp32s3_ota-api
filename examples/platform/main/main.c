/**
 * @file main.c
 * @brief Platform OTA example: single-GET download (disable_auto_redirect)
 *
 * Mirrors update servers that expect one authenticated GET per cycle, no
 * redirects, and a known Content-Length before erasing the OTA slot. Pair with
 * ota_server.py --platform-response to rehearse the header rules added in 0.3.12.
 */

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_console.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "ota-api.h"
#include "protocol_examples_common.h"

#if CONFIG_EXAMPLE_CONNECT_WIFI
#include "esp_wifi.h"
#endif

#define OTA_URL_SIZE          256
#define OTA_WORKER_STACK_SIZE 8192
#define OTA_WORKER_PRIORITY   5

static const char *TAG = "ota_platform";

static SemaphoreHandle_t s_ota_request;
static char s_ota_url[OTA_URL_SIZE];
static volatile bool s_ota_running;

static void fill_platform_config(ota_api_config_t *ota_config)
{
  ota_api_config_t defaults = OTA_API_CONFIG_DEFAULT();
  *ota_config = defaults;
#ifdef CONFIG_EXAMPLE_SKIP_COMMON_NAME_CHECK
  ota_config->skip_common_name_check = true;
#endif
  ota_config->disable_auto_redirect = true;
  ota_config->connect_timeout_ms = CONFIG_EXAMPLE_PLATFORM_CONNECT_TIMEOUT_MS;
  ota_config->timeout_ms = CONFIG_EXAMPLE_PLATFORM_READ_TIMEOUT_MS;

  if (strlen(CONFIG_EXAMPLE_PLATFORM_HTTP_USERNAME) > 0)
  {
    ota_config->http_username = CONFIG_EXAMPLE_PLATFORM_HTTP_USERNAME;
    ota_config->http_password = CONFIG_EXAMPLE_PLATFORM_HTTP_PASSWORD;
  }
}

static void ota_worker_task(void *arg)
{
  ota_api_config_t ota_config;
  fill_platform_config(&ota_config);

  while (1)
  {
    xSemaphoreTake(s_ota_request, portMAX_DELAY);

    ota_config.url = s_ota_url;
    ESP_LOGI(TAG, "Platform update from %s (single GET, no redirects)", ota_config.url);

    esp_err_t err = ota_api_update(&ota_config);
    if (err != ESP_OK)
    {
      ESP_LOGE(TAG, "Update failed (%s). Retry after fixing the server or URL", esp_err_to_name(err));
      s_ota_running = false;
      continue;
    }

    ESP_LOGI(TAG, "Update written; rebooting");
    example_disconnect();
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    esp_restart();
  }
}

static int cmd_ota(int argc, char **argv)
{
  const char *url = (argc > 1) ? argv[1] : CONFIG_EXAMPLE_DEFAULT_FIRMWARE_UPGRADE_URL;

  if (s_ota_running)
  {
    printf("An update is already running\n");
    return 1;
  }

  if (strlen(url) >= sizeof(s_ota_url))
  {
    printf("URL is longer than the %d character limit\n", (int)sizeof(s_ota_url) - 1);
    return 1;
  }

  snprintf(s_ota_url, sizeof(s_ota_url), "%s", url);
  printf("Requesting platform update from %s\n", s_ota_url);

  s_ota_running = true;
  xSemaphoreGive(s_ota_request);
  return 0;
}

static int cmd_version(int argc, char **argv)
{
  (void)argc;
  (void)argv;

  const esp_partition_t *running = esp_ota_get_running_partition();
  const esp_app_desc_t *app_desc = esp_app_get_description();

  printf("project     : %s\n", app_desc->project_name);
  printf("version     : %s\n", app_desc->version);
  printf("compiled    : %s %s\n", app_desc->date, app_desc->time);
  printf("idf version : %s\n", app_desc->idf_ver);
  printf("partition   : %s at offset 0x%08" PRIx32 "\n", running->label, running->address);
  return 0;
}

static int cmd_lab(int argc, char **argv)
{
  (void)argc;
  (void)argv;

  printf("Start the lab server from examples/platform (or any example directory):\n\n");
  printf("  python ../common/ota_server.py --platform-response good\n");
  printf("  python ../common/ota_server.py --platform-response chunked\n");
  printf("  python ../common/ota_server.py --platform-response text_plain\n");
  printf("  python ../common/ota_server.py --platform-response no_type\n");
  printf("  python ../common/ota_server.py --platform-response zero_length\n\n");
  printf("Expected ota_api_update() results with disable_auto_redirect:\n");
  printf("  good       -> ESP_OK (image must differ from the running build)\n");
  printf("  chunked    -> ESP_ERR_INVALID_RESPONSE (positive Content-Length required)\n");
  printf("  text_plain -> ESP_ERR_INVALID_RESPONSE (wrong Content-Type)\n");
  printf("  no_type    -> ESP_ERR_INVALID_RESPONSE (Content-Type header required)\n");
  printf("  zero_length-> ESP_ERR_INVALID_RESPONSE\n");
  return 0;
}

static void register_commands(void)
{
  const esp_console_cmd_t ota_cmd = {
    .command = "ota",
    .help = "Platform download (single GET). Uses the configured URL when omitted",
    .hint = "[url]",
    .func = &cmd_ota,
  };
  ESP_ERROR_CHECK(esp_console_cmd_register(&ota_cmd));

  const esp_console_cmd_t version_cmd = {
    .command = "version",
    .help = "Print the running firmware version and partition",
    .hint = NULL,
    .func = &cmd_version,
  };
  ESP_ERROR_CHECK(esp_console_cmd_register(&version_cmd));

  const esp_console_cmd_t lab_cmd = {
    .command = "lab",
    .help = "Print ota_server.py --platform-response modes and expected errors",
    .hint = NULL,
    .func = &cmd_lab,
  };
  ESP_ERROR_CHECK(esp_console_cmd_register(&lab_cmd));

  ESP_ERROR_CHECK(esp_console_register_help_command());
}

void app_main(void)
{
  ESP_LOGI(TAG, "OTA platform example app_main start");

  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
  {
    ESP_ERROR_CHECK(nvs_flash_erase());
    err = nvs_flash_init();
  }
  ESP_ERROR_CHECK(err);

  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  ESP_ERROR_CHECK(example_connect());

#if CONFIG_EXAMPLE_CONNECT_WIFI
  esp_wifi_set_ps(WIFI_PS_NONE);
#endif

  s_ota_request = xSemaphoreCreateBinary();
  ESP_ERROR_CHECK(s_ota_request != NULL ? ESP_OK : ESP_ERR_NO_MEM);

  BaseType_t created =
    xTaskCreate(&ota_worker_task, "ota_worker", OTA_WORKER_STACK_SIZE, NULL, OTA_WORKER_PRIORITY, NULL);
  ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);

  esp_console_repl_t *repl = NULL;
  esp_console_repl_config_t repl_config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
  repl_config.prompt = "plat>";
  esp_console_dev_uart_config_t uart_config = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_console_new_repl_uart(&uart_config, &repl_config, &repl));

  register_commands();
  ESP_ERROR_CHECK(esp_console_start_repl(repl));

  ESP_LOGI(TAG, "Console ready. Type 'lab' for server fault modes, then 'ota' to download");
}