// Screen start-up and frame push for the Waveshare ESP32-S3-Touch-AMOLED-1.43.
// The set-up mirrors Waveshare's 07_LVGL_Test/lcd_bsp.c (same init commands, same
// chip detection, same +6 column offset on the CO5300), without LVGL.

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "driver/spi_master.h"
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

  const esp_lcd_panel_io_spi_config_t io_config = SH8601_PANEL_IO_QSPI_CONFIG(PIN_LCD_CS, on_trans_done, NULL);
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

  for (int i = 0; i < 2; i++) {
    strip[i] = (uint16_t *)heap_caps_malloc(DISPLAY_W * STRIP_ROWS * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!strip[i]) ESP_LOGE(TAG, "no memory for the screen transfer buffer");
  }
  return id;
}

void display_push(const uint16_t *frame)
{
  if (!panel || !strip[0] || !strip[1] || !frame) return;
  int b = 0;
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
