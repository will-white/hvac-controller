#include "ds18b20.h"
#include <Arduino.h>
#include <cmath>
#include "config.h"
#include "events.h"
#include "onewire.h"

static const uint8_t CMD_SKIP_ROM = 0xCC;   // single device on the bus
static const uint8_t CMD_CONVERT = 0x44;
static const uint8_t CMD_READ_SCRATCH = 0xBE;
static const int16_t RAW_POWER_ON = 0x0550; // 85.0 C: reset value, no conversion yet

static bool present = false;
static bool everRead = false;
static bool converting = false;
static bool lostLogged = false;
static unsigned long convStartMs = 0;
static int failures = 0;
static float lastF = NAN;

uint8_t ds18b20_crc8(const uint8_t* data, int len) {
  uint8_t crc = 0;
  for (int i = 0; i < len; i++) {
    uint8_t b = data[i];
    for (int j = 0; j < 8; j++) {
      uint8_t mix = (crc ^ b) & 1;
      crc >>= 1;
      if (mix) crc ^= 0x8C; // x^8 + x^5 + x^4 + 1, reflected
      b >>= 1;
    }
  }
  return crc;
}

bool ds18b20_decode(const uint8_t sp[9], float* outC) {
  if (ds18b20_crc8(sp, 8) != sp[8]) return false;
  // Config register: bits 0-4 always read 1 and bit 7 reads 0. An all-zero
  // scratchpad (line stuck low) passes the CRC, so this check is what stops it.
  if ((sp[4] & 0x9F) != 0x1F) return false;
  int16_t raw = (int16_t)((sp[1] << 8) | sp[0]);
  if (raw == RAW_POWER_ON) return false;
  // At 9-11 bit resolution the lowest bits are undefined.
  static const int16_t RES_MASK[4] = {~7, ~3, ~1, ~0};
  raw &= RES_MASK[(sp[4] >> 5) & 3];
  *outC = raw / 16.0f;
  return true;
}

static bool startConversion() {
  converting = false;
  present = ow_reset();
  if (!present) return false;
  ow_writeByte(CMD_SKIP_ROM);
  ow_writeByte(CMD_CONVERT);
  converting = true;
  convStartMs = millis();
  return true;
}

static bool readScratchpad(float* outC) {
  if (!ow_reset()) return false;
  ow_writeByte(CMD_SKIP_ROM);
  ow_writeByte(CMD_READ_SCRATCH);
  uint8_t sp[9];
  for (int i = 0; i < 9; i++) sp[i] = ow_readByte();
  return ds18b20_decode(sp, outC);
}

void ds18b20_begin() {
  if (DS18B20_PIN < 0) return;
  if (!ow_begin(DS18B20_PIN)) {
    Serial.printf("DS18B20: GPIO%d could not be configured.\n", DS18B20_PIN);
    return;
  }
  if (startConversion())
    Serial.printf("Wired DS18B20 detected on GPIO%d.\n", DS18B20_PIN);
  else
    Serial.printf("No DS18B20 on GPIO%d (optional wired fallback).\n", DS18B20_PIN);
}

void ds18b20_poll() {
  if (DS18B20_PIN < 0) return;
  if (converting && millis() - convStartMs < DS18B20_CONVERSION_MS) return; // still converting
  float c;
  bool ok = converting && readScratchpad(&c);
  if (ok) {
    lastF = c * 9.0f / 5.0f + 32.0f + DS18B20_OFFSET_F;
    if (!everRead || lostLogged) logEvent("wired sensor reading %.1fF", lastF);
    everRead = true;
    lostLogged = false;
    failures = 0;
  } else if (++failures >= 3 && !isnan(lastF)) {
    lastF = NAN; // same 3-strike rule as the SHT4x
    if (!lostLogged) logEvent("wired sensor lost (3 failed reads)");
    lostLogged = true;
  }
  startConversion();
}

float ds18b20_tempF() { return lastF; }
bool ds18b20_everRead() { return everRead; }
bool ds18b20_present() { return present; }
