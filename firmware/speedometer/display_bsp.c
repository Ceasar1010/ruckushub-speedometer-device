// Screen start-up and frame push for the Waveshare ESP32-S3-Touch-AMOLED-1.43.
// The set-up mirrors Waveshare's 07_LVGL_Test/lcd_bsp.c (same init commands, same
// chip detection, same +6 column offset on the CO5300), without LVGL.

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_sh8601.h"
#include "read_lcd_id_bsp.h"
#include "display_bsp.h"

#define LCD_HOST SPI2_HOST
#define PIN_LCD_CS 9
#define PIN_LCD_PCLK 10
#define PIN_LCD_DATA0 11
#define PIN_LCD_DATA1 12
#define PIN_LCD_DATA2 13
#define PIN_LCD_DATA3 14
#define PIN_LCD_RST 21
#define PIN_LCD_TE 42   // "tearing effect": high while the screen is between redraws

#define STRIP_ROWS 32  // rows sent per transfer (must be even: the panel wants even start/end)

static const char *TAG = "display";

static const sh8601_lcd_init_cmd_t sh8601_init_cmds[] = {
  {0x11, (uint8_t[]){0x00}, 0, 120},
  {0x44, (uint8_t[]){0x01, 0xD1}, 2, 0},
  {0x35, (uint8_t[]){0x00}, 1, 0},
  {0x53, (uint8_t[]){0x20}, 1, 10},
  {0x51, (uint8_t[]){0x00}, 1, 10},
  {0x29, (uint8_t[]){0x00}, 0, 10},
  {0x51, (uint8_t[]){0xFF}, 1, 0},
};
static const sh8601_lcd_init_cmd_t co5300_init_cmds[] = {
  {0x11, (uint8_t[]){0x00}, 0, 80},
  {0xC4, (uint8_t[]){0x80}, 1, 0},
  {0x53, (uint8_t[]){0x20}, 1, 1},
  {0x63, (uint8_t[]){0xFF}, 1, 1},
  {0x51, (uint8_t[]){0x00}, 1, 1},
  {0x29, (uint8_t[]){0x00}, 0, 10},
  {0x51, (uint8_t[]){0xFF}, 1, 0},
};

static esp_lcd_panel_handle_t panel = NULL;
static esp_lcd_panel_io_handle_t io = NULL;
static SemaphoreHandle_t trans_done = NULL;
static uint16_t *strip[2] = {NULL, NULL};
static int x_offset = 0;

static bool on_trans_done(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_io_event_data_t *edata, void *user_ctx)
{
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(trans_done, &woken);
  return woken == pdTRUE;
}

uint8_t display_init(void)
{
  uint8_t id = read_lcd_id();
  x_offset = (id == DISPLAY_ID_SH8601) ? 0 : 6;
  ESP_LOGI(TAG, "screen chip id 0x%02x", id);

  trans_done = xSemaphoreCreateBinary();

  const spi_bus_config_t buscfg = SH8601_PANEL_BUS_QSPI_CONFIG(PIN_LCD_PCLK,
                                                               PIN_LCD_DATA0,
                                                               PIN_LCD_DATA1,
                                                               PIN_LCD_DATA2,
                                                               PIN_LCD_DATA3,
                                                               DISPLAY_W * STRIP_ROWS * 2);
  ESP_ERROR_CHECK_WITHOUT_ABORT(spi_bus_initialize(LCD_HOST, &buscfg, SPI_DMA_CH_AUTO));

  esp_lcd_panel_io_spi_config_t io_config = SH8601_PANEL_IO_QSPI_CONFIG(PIN_LCD_CS, on_trans_done, NULL);
  io_config.pclk_hz = DISPLAY_SPI_MHZ * 1000 * 1000;
  sh8601_vendor_config_t vendor_config = {
    .flags = {
      .use_qspi_interface = 1,
    },
  };
  ESP_ERROR_CHECK_WITHOUT_ABORT(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST, &io_config, &io));

  const esp_lcd_panel_dev_config_t panel_config = {
    .reset_gpio_num = PIN_LCD_RST,
    .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
    .bits_per_pixel = 16,
    .vendor_config = &vendor_config,
  };
  vendor_config.init_cmds = (id == DISPLAY_ID_SH8601) ? sh8601_init_cmds : co5300_init_cmds;
  vendor_config.init_cmds_size = (id == DISPLAY_ID_SH8601)
                                   ? sizeof(sh8601_init_cmds) / sizeof(sh8601_init_cmds[0])
                                   : sizeof(co5300_init_cmds) / sizeof(co5300_init_cmds[0]);
  ESP_ERROR_CHECK_WITHOUT_ABORT(esp_lcd_new_panel_sh8601(io, &panel_config, &panel));
  ESP_ERROR_CHECK_WITHOUT_ABORT(esp_lcd_panel_reset(panel));
  ESP_ERROR_CHECK_WITHOUT_ABORT(esp_lcd_panel_init(panel));
  ESP_ERROR_CHECK_WITHOUT_ABORT(esp_lcd_panel_disp_on_off(panel, true));

  // Tearing-effect signal: ask the screen to pulse it between redraws, and listen on GPIO42.
  uint8_t te_mode = 0x00;
  esp_lcd_panel_io_tx_param(io, (0x02 << 24) | (0x35 << 8), &te_mode, 1);
  gpio_config_t te_conf = {
    .pin_bit_mask = 1ULL << PIN_LCD_TE,
    .mode = GPIO_MODE_INPUT,
    .pull_up_en = GPIO_PULLUP_DISABLE,
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type = GPIO_INTR_DISABLE,
  };
  gpio_config(&te_conf);

  for (int i = 0; i < 2; i++) {
    strip[i] = (uint16_t *)heap_caps_malloc(DISPLAY_W * STRIP_ROWS * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!strip[i]) ESP_LOGE(TAG, "no memory for the screen transfer buffer");
  }
  return id;
}

// Wait for the start of the screen's quiet moment (TE going high), at most about 20 ms.
static int stat_frames = 0, stat_te_missed = 0;
static int64_t stat_us = 0;

static void wait_for_te(void)
{
  int64_t give_up = esp_timer_get_time() + 20000;
  while (gpio_get_level(PIN_LCD_TE) == 1 && esp_timer_get_time() < give_up) {}
  while (gpio_get_level(PIN_LCD_TE) == 0 && esp_timer_get_time() < give_up) {}
  if (esp_timer_get_time() >= give_up) stat_te_missed++;
}

void display_stats(int *frames, float *avg_ms, int *te_missed)
{
  *frames = stat_frames;
  *avg_ms = stat_frames ? (float)stat_us / stat_frames / 1000.0f : 0;
  *te_missed = stat_te_missed;
  stat_frames = 0; stat_us = 0; stat_te_missed = 0;
}

void display_push(const uint16_t *frame)
{
  if (!panel || !strip[0] || !strip[1] || !frame) return;
  int b = 0;
  wait_for_te();
  int64_t t0 = esp_timer_get_time();
  bool in_flight = false;
  for (int y = 0; y < DISPLAY_H; y += STRIP_ROWS) {
    int rows = (DISPLAY_H - y < STRIP_ROWS) ? (DISPLAY_H - y) : STRIP_ROWS;
    const uint16_t *src = frame + y * DISPLAY_W;
    uint16_t *dst = strip[b];
    int n = rows * DISPLAY_W;
    for (int i = 0; i < n; i++) {
      uint16_t c = src[i];
      dst[i] = (uint16_t)((c >> 8) | (c << 8));  // the panel wants the high byte first
    }
    if (in_flight) xSemaphoreTake(trans_done, pdMS_TO_TICKS(200));
    esp_lcd_panel_draw_bitmap(panel, x_offset, y, x_offset + DISPLAY_W, y + rows, dst);
    in_flight = true;
    b ^= 1;
  }
  if (in_flight) xSemaphoreTake(trans_done, pdMS_TO_TICKS(200));
  stat_us += esp_timer_get_time() - t0;
  stat_frames++;
}

void display_brightness(uint8_t level)
{
  if (!io) return;
  int cmd = (0x02 << 24) | (0x51 << 8);  // QSPI "write command" + brightness register
  esp_lcd_panel_io_tx_param(io, cmd, &level, 1);
}

void display_sleep(void)
{
  if (!io) return;
  display_brightness(0);
  esp_lcd_panel_io_tx_param(io, (0x02 << 24) | (0x28 << 8), NULL, 0);  // display off
  vTaskDelay(pdMS_TO_TICKS(20));
  esp_lcd_panel_io_tx_param(io, (0x02 << 24) | (0x10 << 8), NULL, 0);  // sleep in
  vTaskDelay(pdMS_TO_TICKS(120));
}
