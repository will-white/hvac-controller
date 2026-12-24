#ifndef ONEWIRE_H
#define ONEWIRE_H

#include <stdint.h>

// Minimal 1-Wire master (standard speed, one bus, bit-banged on an open-drain
// GPIO with an external pull-up). Device-only: the native test build replaces
// it with a stub bus that has nothing attached. Each time slot runs with
// interrupts briefly masked (<= ~70 us) so WiFi can't stretch it.
bool ow_begin(int pin);         // false = pin could not be configured
bool ow_reset();                // true = a device answered with a presence pulse
void ow_writeByte(uint8_t b);
uint8_t ow_readByte();

#endif // ONEWIRE_H
