#ifndef SENSORS_H
#define SENSORS_H

// Sensor abstraction. Indoor read order per value: unit-test mock
// (g_isTesting) → console sim override → fresh remote report → wired DS18B20
// (ds18b20.cpp) → local SHT4x (optional fallback) → NAN. Humidity comes only
// from the probe or the SHT4x. NAN is the honest "no data" answer; the control
// layer distinguishes "never commissioned" (waits quietly) from "sensor died"
// (faults).
enum IndoorSource { INDOOR_NONE, INDOOR_PROBE, INDOOR_WIRED, INDOOR_SHT4X };

void sensors_begin();             // also starts the DS18B20
IndoorSource sensors_indoorSource(); // which source the last indoor read used
const char* indoorSourceName(IndoorSource s); // "probe" | "wired" | "sht4x" | "none"
// Pure source selection (boot-tested): fills *outF, NAN when nothing is usable.
IndoorSource sensors_pickIndoor(bool remoteFresh, float remoteF, float wiredF, float sht4xF,
                                float* outF);
bool sensors_indoorPresent();     // local SHT4x detected
bool sensors_hasEverHadData();    // any indoor source has ever produced a reading

// Transport-agnostic ingestion for remote wireless probes (Zigbee, MQTT,
// ESP-NOW — whatever lands later calls this; console `remote` emulates it).
// tempF in Fahrenheit; pass NAN for rhPct if the probe has no humidity.
void sensors_injectRemote(float tempF, float rhPct);
bool sensors_remoteFresh();       // a remote report exists and is not stale
// Bench/outage testing: treat the current report as stale right now instead
// of after REMOTE_SENSOR_STALE_MINS. The next real report clears it.
void sensors_expireRemote();

// Outdoor feeds, priority-ordered: a fresh LOCAL probe report (Zigbee via
// Zigbee2MQTT later; console `outdoor` today) always outranks the weather API.
void sensors_injectOutdoorProbe(float tempF);   // staleness: REMOTE_SENSOR_STALE_MINS
void sensors_injectOutdoorWeather(float tempF); // staleness: OUTDOOR_STALE_MINS
const char* sensors_outdoorSource();            // "probe" | "weather" | "none" (diagnostics)

float readTemperature();          // indoor, in DEFAULT_TEMP_UNIT
float readOutdoorTemperature();   // probe > weather feed > NAN when neither is fresh
float readHumidity();             // indoor %RH

#endif // SENSORS_H
