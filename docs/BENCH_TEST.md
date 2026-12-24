# Bench test

Prove the controller on the bench before it goes near the furnace: board on
USB, nothing on the relay terminals (they just click and light their LEDs), and
the real Zigbee network feeding it. Every step lists what to run and what you
should see, so a person or an agent on the laptop can follow it. Stop at the
first step that doesn't match and fix that before going on.

The wired DS18B20 isn't needed here; its step is at the end, for when it
arrives.

## Running commands

The board is on the laptop's USB. Console commands go over the serial port with
RTS held low (never use a monitor that asserts RTS; see CLAUDE.md).

| | Windows | macOS / Linux |
|---|---|---|
| Needs | Docker Desktop; PlatformIO's esptool on the host (`~/.platformio/packages/tool-esptoolpy`) | Docker; `pip install esptool pyserial` |
| Flash (keeps settings) | `scripts\flash.ps1` | `scripts/flash.sh` |
| Run console commands | `scripts\monitor.ps1 -Send 'status','sensors'` | `scripts/console.py status sensors` |
| Watch for N seconds | `scripts\monitor.ps1 -Seconds 60` | `scripts/console.py -s 60` |
| Native tests (no board) | `scripts\native-test.ps1` | `scripts/native-test.sh` |

Quote a command that contains spaces: `scripts/console.py "net set wifi_ssid My Network"`.

## 0. Prepare

1. `src/secrets.h` (copy `secrets.h.example`) with:
   - `WIFI_SSID` / `WIFI_PASSWORD`
   - `MQTT_HOST`, `MQTT_PORT`, `MQTT_USER`, `MQTT_PASS`: your broker
   - `Z2M_INDOOR_TOPIC`: the probe's Zigbee2MQTT topic, e.g. `zigbee2mqtt/living_room_sensor`
   - `OTA_PASSWORD`: needed for browser uploads (step 8)
   - `WEATHER_LATITUDE` / `WEATHER_LONGITUDE`: optional
2. In Zigbee2MQTT, set `retain: true` on the probe, and leave temperatures in °C (the default).
3. Board on USB only. No 24VAC wiring. The MOD-IO2 is optional: its relays only switch with 12 V on its own barrel jack.

## 1. Flash and boot

Run `scripts/flash.sh`, then wait about 15 s and run `console.py status version`.

Expect:
- `--- Self-Test Suite Complete: 0 failure(s) ---` in the boot output (`console.py -s 20` right after flashing shows it)
- `Firmware r<N>-<sha7> (<full sha>, slot app0)`, and no `trial boot` line
- `WiFi: up | time: synced`
- `Update mode: auto`

The first flash of this build must be over USB: it brings the new partition table and bootloader (rollback support).

## 2. Zigbee probe

Run `console.py sensors log`.

Expect:
- `indoor 70.3F (probe)`, matching the reading in Zigbee2MQTT / Home Assistant
- `remote fresh`
- a `remote report: ...` event in the log

Then warm the probe in your hand for a minute: the next `sensors` shows the change. Aqara probes report on change, roughly 0.5 °F steps.

## 3. Control decisions (relays click, nothing is wired)

| Run | Expect |
|---|---|
| `mode heat` then `hold 85 90 1` | REL1 (heat) clicks on within 5 s, and REL3 (fan) with it |
| `hold 60 65 1` | Heat turns off once its 3-minute minimum run is done; the fan runs a 90 s purge, then stops |
| `mode cool` then `hold 50 55 1` | REL2 (cool) waits out the compressor's 5-minute minimum off-time from boot, then clicks on |
| `hold off`, then `mode auto` | Back to the schedule |

`log` shows each relay change. `status` shows `Targets: ... [hold]` while a hold is active. During the weekday "Away" period (08:30–17:30) the schedule's fan mode is circulate, so REL3 can also run on its own for 15 minutes an hour; that's expected.

## 4. Hub outage (no wired sensor yet)

| Run | Expect |
|---|---|
| `remote stale` | `sensors` shows `(none)`; `status` shows `NO INDOOR READING`; every relay off; the LED blinks fast; **no** fault (`fault:0`) |
| `remote 70` (or wait for the probe's next report) | `indoor reading back` in the log; normal control resumes on its own, with no `reset fault` needed |

For a real outage, stop Zigbee2MQTT or unplug the dongle. The probe goes stale after 90 minutes (real time on purpose), and the same thing happens.

## 5. Dashboard

Open `http://<board IP>/`. The IP is in `log`: `web dashboard up at http://...`.

Expect:
- live temperature, with `indoor sensor: probe`
- mode buttons that change `status`
- a Firmware card showing the version and `up to date`

## 6. Home Assistant

Expect a **Thermostat** climate entity under an "HVAC Controller" device, with its firmware version shown. Changing the mode or a setpoint in HA shows up in `log` (`mqtt: mode -> ...`); a setpoint change becomes a temporary hold.

## 7. Automatic WiFi update

1. Push any firmware change to `wip`, or ask the agent to. CI tests it, builds it, and publishes it as the `wip-latest` release (about 5 minutes).
2. Click **Check now** on the dashboard, or run `update check`, then `update`.
3. Expect, in order:
   - `update available: r<N+1>-...`
   - with heat and cool idle: relays off, the board reboots
   - `verifying r<N+1>...` (about 5 minutes)
   - `firmware r<N+1>... verified`

Without clicking, it checks by itself 2 minutes after WiFi comes up, then every 6 hours.

## 8. Rollback

1. Download `rollback-test.bin` from the `wip-latest` release on GitHub. It is the same build with one self-test that fails on purpose. The thermostat never downloads it by itself.
2. Open `http://<board IP>/update` (user `admin`, your OTA password) and upload it.
3. Expect:
   - a reboot
   - `ROLLBACK TEST BUILD: deliberate failure ... [FAIL]` in the boot output
   - `rollback: 1 self-test(s) failed`
   - another reboot, back on the previous build
   - `update` then shows `update upload failed and was rolled back`, and `version` shows the version from before

## 9. USB recovery keeps settings

Run `scripts/flash.sh` again, then `console.py net status`.

Expect your WiFi/MQTT settings still in place (passwords show as `********`), WiFi back up, and no `NVS schema` reset message.

## 10. Soak

Leave it running for 24–48 hours with the probe reporting normally. Then run `console.py health log` and `console.py "log file"`.

Expect:
- one `=== BOOT ===` marker per intended reboot only
- no `task-watchdog` or `panic` reset reasons
- `health` with no new warnings

## Later: wired DS18B20

Once it's wired (see README, *Wired fallback sensor*; disconnect the old cable from the furnace's 24VAC first):

| Run | Expect |
|---|---|
| `sensors` | `wired present 69.8F` |
| `remote stale` | `sensors` shows `(wired)`; control continues; no `NO INDOOR READING` |
| Compare with a reference thermometer | Set `DS18B20_OFFSET_F` in `config.h` to the difference |
