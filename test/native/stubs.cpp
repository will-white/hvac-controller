// Networking modules are not part of the native build (WiFi, TLS, HTTP and
// MQTT have no host shims). These stand-ins report "offline", which is a
// state the firmware must handle anyway.
#include "hvac_tests.h"
#include "mqtt.h"
#include "net_time.h"
#include "onewire.h"
#include "ota.h"
#include "weather.h"
#include "web.h"

void net_time_begin() {}
void net_time_poll() {}
bool isWifiConnected() { return false; }
bool isTimeValid() { return g_isTesting; } // same contract as net_time.cpp offline

void mqtt_begin() {}
void mqtt_poll() {}
bool mqtt_connected() { return false; }

void weather_poll() {}
void web_poll() {}

void ota_begin() {}
void ota_bootSelfTest(int) {}
void ota_poll() {}
void ota_requestCheck() {}
void ota_requestInstall() {}
void ota_setMode(OtaMode) {}
OtaMode ota_mode() { return OTA_OFF; }
const char* ota_statusText() { return "native build"; }
const char* ota_availableVersion() { return ""; }
bool ota_verifying() { return false; }
void ota_printStatus() {}

// A simulated 1-Wire bus with one DS18B20 that scenarios can plug in or pull
// (native_fakeDs*). Empty by default, so the unit tests see no sensor.
#include "ds18b20.h"
static bool fakePresent = false;
static int16_t fakeRaw = 0;
static uint8_t fakeSp[9];
static int fakeReadIdx = 9;
static uint8_t fakeLastCmd = 0;

void native_fakeDsPlug(bool present) { fakePresent = present; }
void native_fakeDsSetC(float c) { fakeRaw = (int16_t)(c * 16.0f); }

bool ow_begin(int) { return true; }
bool ow_reset() { fakeReadIdx = 9; return fakePresent; }
void ow_writeByte(uint8_t b) {
  if (!fakePresent) return;
  fakeLastCmd = b;
  if (b == 0xBE) { // read scratchpad: serve the current temperature, 12-bit config
    uint8_t sp[9] = {(uint8_t)(fakeRaw & 0xFF), (uint8_t)((fakeRaw >> 8) & 0xFF), 0x4B, 0x46, 0x7F, 0xFF, 0x0C, 0x10, 0};
    sp[8] = ds18b20_crc8(sp, 8);
    for (int i = 0; i < 9; i++) fakeSp[i] = sp[i];
    fakeReadIdx = 0;
  }
}
uint8_t ow_readByte() {
  // An absent device leaves the line pulled up: all ones.
  if (!fakePresent || fakeReadIdx >= 9) return 0xFF;
  return fakeSp[fakeReadIdx++];
}
