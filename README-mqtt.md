# MQTT readings

The thermostat firmware supports only **MQTT 3.1.1**.

Open **Thermostat**, press the dial for **Thermostat Settings**, then select **MQTT settings**. The **Broker**, **Topic prefix**, **Username**, and **Password** rows open editors. Enter the broker hostname or IP address, optionally followed by a port, for example `192.168.1.50:1883`. The firmware uses plain MQTT on port 1883 by default.

Turn the dial to change a character, press **BOOT** to move forward, and press **USER** to move back. Hold **BOOT** for two seconds to save the field. Hold **USER** for two seconds to erase from the cursor to the end. Press **USER** at the first character to cancel the edit. The password editor masks characters outside the cursor. Leave the prefix blank to use the device-specific prefix, and leave the username and password blank if the broker allows anonymous connections.

USB setup is still available while the MQTT settings list is open. Type `mqtt setup` and enter the broker URI, topic prefix, username, and password as prompted.

## SSL

1. Configure a TLS listener on Mosquitto. Keep the broker login and use a server certificate whose hostname matches the address you will enter on the LilyGO.
2. In **MQTT Settings**, set **Broker** to that hostname. Omit the port to use the SSL default of **8883**, or enter the port explicitly. If the saved address includes `:1883`, replace or remove it.
3. While the MQTT settings list is open, paste the CA certificate into USB serial, including the `BEGIN CERTIFICATE` and `END CERTIFICATE` lines. You can also type `mqtt ca` first to get a prompt. The firmware saves the certificate when it receives the final line.
4. Enable **SSL** and **Publishing**. The client waits for a synchronized clock, verifies the broker certificate, and shows **Connected (SSL)** once connected. The SSL setting and CA survive reboot.

Select **Publishing** to enable it. The device remembers the settings and publishes in the background after Wi-Fi connects. It publishes valid readings on each broker connection, then checks them every 30 seconds. Temperature and humidity publish independently only when their one-decimal values change. Messages are retained at QoS 1.

| Topic relative to the prefix | Payload |
| --- | --- |
| `temperature` | Temperature in °C, for example `21.4` |
| `humidity` | Relative humidity in percent, for example `46.2` |
| `availability` | `online` when readings are valid, or `offline` when unavailable |
| `heating` | `ON` or `OFF` for the last heat signal successfully transmitted by the thermostat |
| `target` | Retained thermostat setpoint in °C, for example `21.5` |
| `target/set` | Publish a setpoint in °C when the thermostat is connected. Leave retain off. |

Subscribe to `<prefix>/#` to see all topics. Availability indicates whether readings are valid. Unchanged readings have no periodic refresh. The heating topic updates when the transmitted state changes. It has no retained value until the first successful transmission after boot. Boiler operation requires separate receiver feedback.

MQTT setpoints use the same 5–35 °C range and 0.5 °C steps as the dial. Values within range are rounded to the nearest step, then saved and published on `target`. Changing the setpoint with the dial also updates `target` when the edit is committed. The thermostat ignores retained commands replayed at subscription time.

An MQTT setpoint takes effect immediately. If the thermostat readings are visible, the new target is underlined for five seconds.
