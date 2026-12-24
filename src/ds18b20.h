#ifndef DS18B20_H
#define DS18B20_H

#include <stdint.h>

// Wired indoor fallback: one DS18B20 on 1-Wire (DS18B20_PIN in config.h, -1 =
// disabled), meant to sit in the living space at the old wall-thermostat spot
// and reach the controller over the old thermostat cable. Non-blocking: each
// poll collects the previous conversion and starts the next one, so a reading
// is at most one control tick old and the loop never waits the ~750 ms
// conversion. Hot-pluggable: an absent sensor is probed again every poll.
void ds18b20_begin();
void ds18b20_poll();             // once per control tick (rate-limited inside)
float ds18b20_tempF();           // last good reading incl. DS18B20_OFFSET_F; NAN when none
bool ds18b20_everRead();         // has produced a valid reading since boot
bool ds18b20_present();          // answered the last bus reset

// Pure helpers (boot-tested).
uint8_t ds18b20_crc8(const uint8_t* data, int len); // Maxim 1-Wire CRC-8
// Validates a 9-byte scratchpad (CRC, config-register signature, power-on
// 85 C value) and decodes it to Celsius. false = not a usable reading.
bool ds18b20_decode(const uint8_t scratchpad[9], float* outC);

#endif // DS18B20_H
