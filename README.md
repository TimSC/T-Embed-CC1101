# T-Embed Salus Thermostat

This firmware turns a LilyGO **T-Embed-CC1101** and an external **SHT41** sensor into a local thermostat for a **Salus RT300RF** receiver. It builds on the LilyGO factory firmware, which provides the display, rotary dial, and hardware diagnostics. The Thermostat page reads room temperature and humidity, lets you set a target, and can send heat requests over the CC1101 radio. The thermostat can be read and controlled via MQTT.

Note that there may be variants or revisions that this firmware doesn't support. This project is mainly aimed at hobbyists that are not afraid to do some tinkering. Compatibility is not guaranteed.

## Hardware

- LilyGO T-Embed-CC1101 with ESP32-S3.
- An SHT41 temperature and humidity sensor connected to the board’s I²C bus at address `0x44`.
- A Salus RT300RF receiver configured for the thermostat’s dedicated address if using live radio control.

See the [device README](README-device.md) for board details and the [Salus protocol notes](SalusRT300RF.md) for the capture and decoding results.

## Build and upload

The PlatformIO project builds `firmware/rt300rf` with the `T_Embed_CC1101` environment. From the repository root, install PlatformIO if needed and run the build.

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install platformio
pio run -e T_Embed_CC1101
```

To upload, put the board into [download mode](docs/download_mode.md), then run the following command with the board’s serial port. Press **RST** with **BOOT** released after upload.

```bash
pio run -e T_Embed_CC1101 -t upload --upload-port /dev/ttyACM0
```

The optional USB serial monitor runs at **115200 baud**.

```bash
pio device monitor --port /dev/ttyACM0 --baud 115200
```

## Use the thermostat

1. The device opens directly to **Thermostat**, showing current temperature, target temperature, and relative humidity. The current reading is orange while the thermostat calls for heat and light blue otherwise.
2. Turn the dial to adjust the green target temperature in **0.5 °C** steps. The target is underlined while editing and takes effect after **five seconds** without dial input.
3. Press the center of the dial (**BOOT**) to open settings. Use **USER** to go back. Settings include the RF address, maximum duty-cycle setting, and **Radio TX** toggle.

Open **Thermostat → Settings → Screen** to set the idle dimming delay and brightness. The default is **30 seconds** at **25%** backlight level. Turn the dial or press either button to restore full brightness. Dimming keeps the thermostat and networking running.

Open **Thermostat → Settings → Time** to view the local clock, turn Wi‑Fi time sync on or off, choose a time zone, or select **Sync now**. Sync is enabled by default and the initial zone is UK / Ireland, with automatic seasonal clock changes. Both settings survive a reboot. Once synchronized, the clock continues running while the device is powered, including during a Wi‑Fi outage.

Time sync starts after Wi‑Fi has been connected for ten seconds.

After the first time sync, the thermostat stores one valid temperature and humidity reading per 10-minute UTC slot. It prefers a mounted microSD card and falls back to internal flash. The active log removes records older than 30 days. SD and flash keep separate history, and existing records stay on their original storage. A separate one-hour RAM log takes one valid reading per minute using elapsed time since boot and is cleared by a reboot.

From the **Time** screen, use the USB serial monitor to enter `log history` for the active SD or flash log or `log recent` for the RAM log. Both export CSV with temperature in °C and humidity in % RH. The persistent log uses UTC Unix seconds and the RAM log uses seconds since boot. Enter `log cancel` to stop an export.

Open **Temperature log** or **Humidity log** in Thermostat Settings to view a graph. Turn the dial to select **1 hour**, **6 hours**, **24 hours**, **7 days**, or **30 days**. The graph uses available SD or flash readings for that range, with the one-hour RAM log as a fallback. It refreshes when opened or when the range changes. Press **USER** to return to settings.

Edit **Primary NTP** or **Fallback NTP** in the same menu to use a hostname or IPv4 address. The defaults are `pool.ntp.org` and `time.cloudflare.com`. Turn the dial to change a character, press **BOOT** or **USER** to move forward or back, and hold **BOOT** for two seconds to save. Hold **USER** to erase from the cursor onward. Saving restarts sync when Wi‑Fi time sync is enabled and connected. Leave the fallback blank to use only the primary.

The target defaults to **20 °C**. The thermostat requests heat at **0.5 °C below** the target and cancels it at **0.5 °C above** the target. The target, jumper selection, and duty-cycle setting survive a restart.

## Radio behavior

Temperature sampling starts at boot and continues in the background while the device is awake. Radio TX is disabled by default. The firmware saves the enabled or disabled setting and, if enabled, resumes sending at **868.286 MHz** after the first valid sensor reading. It sends on demand changes and refreshes the current request every **10 minutes**, including while you browse Hardware test. Disabling TX initiates an OFF request if heat may have been requested. The display reports the requested state. It has no feedback from the boiler confirming that the boiler fired.

With Radio TX enabled, the first request after reboot is **OFF**. Before transmitting **ON**, the firmware saves the receiver address so that it can send **OFF** to the same address after a reset, even if Radio TX was disabled while an OFF request was pending. A sensor fault or stale reading gives OFF priority over new heat requests. Failed safety OFF attempts retry after five seconds, subject to the airtime budget. A 20-second loop watchdog reboots the LilyGO if the control loop stalls.

The receiver does not acknowledge these commands. The LilyGO can attempt shutdown while its radio and power are available. Protection against loss of transmitter power, lost RF, or a stuck relay requires independent receiver or boiler-side protection.

While Thermostat Radio TX is enabled or an OFF request is pending, the device stays awake and the CC1101 test pages are unavailable. Disable Thermostat Radio TX to use those pages or put the device to sleep.

**Max duty cycle** offers **Off** and **1% through 5%**, with **1%** as the default. The CC1101 shares a rolling five-minute budget for sends in the 868.0–868.6 MHz band, including manual tests. The budget conservatively counts the time spent in each radio transmit call and leaves room for a thermostat OFF burst. **Off** disables throttling. The budget is held in RAM and starts empty at boot.

If the budget is full, the thermostat holds only the latest requested heat state. A new request replaces the pending one, and the display shows when TX is held. The 10-minute refresh timer runs independently of the airtime budget.

**UK limit.** At 868.286 MHz, Ofcom IR 2030 entry **IR2030/1/16** allows up to **25 mW ERP** in the 868.0–868.6 MHz band. Under the duty-cycle option, the transmitter may be on air for at most **1% of any continuous hour (36 seconds)**, including repeats and refreshes. Ofcom also permits compliant spectrum-access and interference-mitigation techniques as an alternative. The firmware’s budget is an estimate. Compliance depends on actual airtime and radiated power. [Ofcom IR 2030, entry 1/16](https://www.ofcom.org.uk/siteassets/resources/documents/spectrum/interface-requirements/ir-2030.pdf?v=426935#page=20)

## Project layout

| Path | Contents |
| --- | --- |
| [`firmware/rt300rf/page_thermostat.h`](firmware/rt300rf/page_thermostat.h) | Thermostat UI, setpoint, and heat-request logic |
| [`firmware/rt300rf/sht41.h`](firmware/rt300rf/sht41.h) | Shared SHT41 measurement code |
| [`firmware/rt300rf/salus_tx.h`](firmware/rt300rf/salus_tx.h) | Salus frame construction and thermostat transmit adapter |
| [`SalusRT300RF.md`](SalusRT300RF.md) | Protocol findings and receiver diagnostics |

## Wi-Fi

From the thermostat, press the dial for **Thermostat Settings** and select **WiFi settings** to see the current connection status, network, IP address, and signal strength. Choose **Connect to network** to scan and open **Select Network**. Turn the dial to highlight your network and press it to select. For a secured network, turn the dial to cycle through spaces, lowercase and uppercase letters, digits, and symbols. Press **BOOT** to move forward or **USER** to move back. **USER** on the first character returns to the network list. The screen shows the password with the current character underlined. Hold **BOOT** for two seconds to finish. Spaces at the end are trimmed. Open networks go straight to the profile picker. Select one of the two slots and press the dial to save it in ESP32 Preferences.

Use **Forget profile** to remove a saved network, or **Enable/disable profile** to control whether the firmware uses it for automatic connections. Disabling a profile keeps its credentials.

You can also set up a network from the USB serial monitor while the WiFi page is open. Type `wifi set 1`, then enter the SSID and password on separate lines when prompted. Send an empty password line for an open network.

Use `wifi set 2` for a second network, `wifi list` to see saved SSIDs, or `wifi clear 1` / `wifi clear 2` to remove a profile. The connection runs in the background, tries enabled profiles directly at boot, and stays active when you leave the Wi-Fi page. The network list refreshes only when you request a scan. Thermostat control continues locally.

## MQTT

See [MQTT setup, topics, and target temperature control](README-mqtt.md).

## Credits

The Salus RT300RF protocol work builds on the rtl_433 community’s decoder configuration, which provided the starting point for interpreting and verifying the captured frames. [rtl_433 SalusRT300RF.conf](https://github.com/merbanan/rtl_433/blob/master/conf/SalusRT300RF.conf)
