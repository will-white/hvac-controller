#include "onewire.h"
#include <Arduino.h>
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"

// Timings from Maxim AN126, standard speed. The read sample point (13 us after
// the slot starts) leaves ~10 us for the line to rise through the cable's
// capacitance: on long runs, use a stronger pull-up (2.2k) rather than 4.7k.
static gpio_num_t owPin = GPIO_NUM_NC;
static portMUX_TYPE owMux = portMUX_INITIALIZER_UNLOCKED;

bool ow_begin(int pin) {
  gpio_config_t c = {};
  c.pin_bit_mask = 1ULL << pin;
  c.mode = GPIO_MODE_INPUT_OUTPUT_OD; // drive low or release; input stays readable
  c.pull_up_en = GPIO_PULLUP_ENABLE;  // keeps an empty connector from floating
  c.pull_down_en = GPIO_PULLDOWN_DISABLE;
  c.intr_type = GPIO_INTR_DISABLE;
  if (gpio_config(&c) != ESP_OK) return false;
  owPin = (gpio_num_t)pin;
  gpio_set_level(owPin, 1);
  return true;
}

bool ow_reset() {
  if (owPin == GPIO_NUM_NC) return false;
  if (gpio_get_level(owPin) == 0) return false; // line held low: shorted or no pull-up
  gpio_set_level(owPin, 0);
  esp_rom_delay_us(480); // reset pulse: minimum only, so an interrupt may stretch it
  portENTER_CRITICAL(&owMux);
  gpio_set_level(owPin, 1);
  esp_rom_delay_us(70);
  bool presence = gpio_get_level(owPin) == 0;
  portEXIT_CRITICAL(&owMux);
  esp_rom_delay_us(410);
  return presence;
}

static void writeBit(bool one) {
  portENTER_CRITICAL(&owMux);
  gpio_set_level(owPin, 0);
  esp_rom_delay_us(one ? 6 : 60);
  gpio_set_level(owPin, 1);
  portEXIT_CRITICAL(&owMux);
  esp_rom_delay_us(one ? 64 : 10);
}

static bool readBit() {
  portENTER_CRITICAL(&owMux);
  gpio_set_level(owPin, 0);
  esp_rom_delay_us(3);
  gpio_set_level(owPin, 1);
  esp_rom_delay_us(10);
  bool v = gpio_get_level(owPin) != 0;
  portEXIT_CRITICAL(&owMux);
  esp_rom_delay_us(53);
  return v;
}

void ow_writeByte(uint8_t b) {
  for (int i = 0; i < 8; i++) writeBit((b >> i) & 1); // LSB first
}

uint8_t ow_readByte() {
  uint8_t b = 0;
  for (int i = 0; i < 8; i++) if (readBit()) b |= (uint8_t)(1 << i);
  return b;
}
