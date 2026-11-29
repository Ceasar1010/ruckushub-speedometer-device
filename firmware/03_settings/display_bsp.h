// Screen start-up and frame push for the Waveshare ESP32-S3-Touch-AMOLED-1.43.
// Written in C, like Waveshare's own example, so their driver macros compile unchanged.
#ifndef DISPLAY_BSP_H
#define DISPLAY_BSP_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define DISPLAY_W 466
#define DISPLAY_H 466
#define DISPLAY_ID_SH8601 0x86

// Screen link speed. 80 MHz sends a picture in about 11 ms (40 MHz: about 22 ms), so a
// whole picture arrives before the screen redraws: no tearing. If the picture looks
// garbled or flickers on your board, change this to 40.
#define DISPLAY_SPI_MHZ 80

// Starts the screen. Returns the chip ID (0x86 = SH8601, anything else = CO5300).
uint8_t display_init(void);

// Sends a full 466 x 466 RGB565 frame (normal ESP32 byte order) to the screen.
void display_push(const uint16_t *frame);

// Screen brightness, 0 (off) to 255 (full).
void display_brightness(uint8_t level);

// Screen off and into its low-power sleep (before the ESP32 goes to deep sleep).
void display_sleep(void);

// Timing since the last call (for the Serial Monitor): pictures sent, average send time
// in ms, and how many times the screen's sync signal (TE) didn't arrive in time.
void display_stats(int *frames, float *avg_ms, int *te_missed);

#ifdef __cplusplus
}
#endif
#endif
